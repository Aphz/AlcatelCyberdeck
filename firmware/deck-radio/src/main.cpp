// deck-radio: la ESP32-C6 escanea Wi-Fi y BLE y lo manda como líneas JSON
// (docs/PROTOCOLO-RADIO.md) por USB-CDC y por BLE GATT, los dos a la vez. Solo
// escucha: no transmite tramas de ataque. El barrido Wi-Fi activo manda los
// probe request normales de cualquier equipo que busca redes; el BLE es pasivo.
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <protocolo.h>

#include "ble_gatt.h"

#if ARDUINO_USB_CDC_ON_BOOT != 1
#error "deck-radio necesita ARDUINO_USB_CDC_ON_BOOT=1: Serial tiene que ser el USB nativo"
#endif

namespace {

constexpr const char *FW = "deck-radio 0.1.0";
constexpr const char *CHIP = "esp32c6";
constexpr uint32_t MS_POR_CANAL = 120;      // barrido Wi-Fi activo, por canal
constexpr uint32_t LIMITE_WIFI_MS = 10000;  // si el barrido no termina, se da por perdido
constexpr uint32_t SEG_BLE = 5;             // duración de cada barrido BLE
// Con un central BLE conectado, el barrido BLE baja de 90/100 ms a 40/160 ms y
// entre barridos Wi-Fi hay una pausa (ver "Coexistencia" en el protocolo).
constexpr uint32_t VENTANA_BLE_MS = 90, INTERVALO_BLE_MS = 100;
constexpr uint32_t VENTANA_BLE_CONECTADO_MS = 40, INTERVALO_BLE_CONECTADO_MS = 160;
constexpr uint32_t PAUSA_WIFI_CONECTADO_MS = 250;
constexpr uint32_t CADA_ESTADO_MS = 5000;
constexpr uint32_t ESPERA_REINTENTO_MS = 1000;

enum class Fase { libre, wifi, ble };

// Configuración pedida por el host (es lo que informa `estado`).
proto::Que modo = proto::Que::ambos;
bool parado = false;
int canal = 0;

// Qué está corriendo ahora. Con "ambos" se alterna Wi-Fi y BLE, que en la C6
// comparten la radio.
Fase fase = Fase::libre;
Fase ultima = Fase::ble;  // así el primer barrido de "ambos" es Wi-Fi
uint32_t inicio_fase = 0, n_fase = 0, ultimo_estado = 0, no_antes_de = 0;

char buf[proto::TAM_BUF];
proto::LectorLineas lector;      // órdenes por USB
proto::LectorLineas lector_ble;  // órdenes por BLE: no se mezclan medias líneas
proto::LimitadorMac limitador;

// Lo que el callback BLE (otra tarea) deja en la cola; solo loop() escribe.
struct Aviso {
  char mac[18];
  uint8_t name[32];  // sin scan response el nombre cabe en 29 bytes
  uint8_t name_len;
  int16_t rssi;
  uint32_t ts;
};
QueueHandle_t cola_ble;
volatile bool ble_termino = false;
BLEScan *escaner = nullptr;

class AlVerBle : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    Aviso a = {};
    snprintf(a.mac, sizeof a.mac, "%s", d.getAddress().toString().c_str());
    String nombre = d.haveName() ? d.getName() : String();
    a.name_len = nombre.length() < sizeof a.name ? nombre.length() : sizeof a.name;
    memcpy(a.name, nombre.c_str(), a.name_len);
    a.rssi = d.getRSSI();
    a.ts = millis();
    xQueueSend(cola_ble, &a, 0);  // con la cola llena se pierde el aviso; vendrá otro
  }
} al_ver_ble;

void al_terminar_ble(BLEScanResults) { ble_termino = true; }

// Líneas botadas porque ningún host leía a tiempo. Sin campo en el protocolo
// v1: se ve con un depurador o se agrega a `estado` en una versión futura.
uint32_t descartadas = 0;

// Entrega la línea de `buf` por todos los transportes con un host: el USB y el
// BLE suscrito. En cada uno va entera o no va: si el host no lee, el buffer se
// llena y se bota la línea al tiro, sin esperar ni cortarla. Devuelve true si
// salió por alguno (o si nadie escucha, como cuando no hay host USB).
bool emitir(size_t n) {
  if (n == 0) return false;
  bool usb_atento = Serial, usb_salio = false;
  if (!usb_atento || Serial.availableForWrite() >= (int)n) {
    // Sin host, el core bota lo más viejo del buffer y deja lo nuevo.
    Serial.write(reinterpret_cast<const uint8_t *>(buf), n);
    usb_salio = true;
  }
  bool ble_atento = ble_gatt::activo();
  bool ble_salio = ble_atento && ble_gatt::encolar(buf, n);
  if (!usb_atento && !ble_atento) return true;
  if ((usb_atento && usb_salio) || ble_salio) return true;
  descartadas++;
  return false;
}

const char *nombre_modo() {
  if (parado) return "parado";
  return modo == proto::Que::wifi ? "wifi" : modo == proto::Que::ble ? "ble" : "ambos";
}

void emitir_estado() {
  uint32_t uptime = esp_timer_get_time() / 1000000;
  emitir(proto::armar_estado(buf, nombre_modo(), canal, uptime, -1));  // sin divisor: null
}

void emitir_error(const char *msg) { emitir(proto::armar_error(buf, "interno", msg)); }

const char *nombre_auth(wifi_auth_mode_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return "open";
    case WIFI_AUTH_WEP: return "wep";
    case WIFI_AUTH_WPA_PSK: return "wpa";
    case WIFI_AUTH_WPA2_PSK:
    case WIFI_AUTH_WPA_WPA2_PSK: return "wpa2";
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK:
    case WIFI_AUTH_WPA3_EXT_PSK:
    case WIFI_AUTH_WPA3_EXT_PSK_MIXED_MODE: return "wpa3";
    case WIFI_AUTH_WPA2_ENTERPRISE:
    case WIFI_AUTH_WPA2_WPA3_ENTERPRISE: return "wpa2-ent";
    default: return "otro";  // OWE, WAPI, WPA3-Enterprise, etc.
  }
}

void atender(const proto::Resultado &r) {
  using proto::Orden;
  if (r.fallo != proto::Fallo::ninguno) {
    emitir(proto::armar_error(buf, proto::nombre_fallo(r.fallo), r.msg));
    return;
  }
  switch (r.orden) {
    case Orden::ninguna: return;  // línea en blanco
    case Orden::hola: emitir(proto::armar_hola(buf, FW, CHIP)); break;
    case Orden::estado: emitir_estado(); break;
    case Orden::escanear:
      modo = r.que;
      parado = false;
      break;
    case Orden::parar:
      parado = true;
      if (fase == Fase::ble) escaner->stop();  // el Wi-Fi en curso termina solo
      break;
    case Orden::canal: canal = r.n; break;  // vale desde el próximo barrido
  }
  emitir(proto::armar_ok(buf, proto::nombre_orden(r.orden)));
}

void alimentar(proto::LectorLineas &l, char c) {
  switch (l.agregar(c)) {
    case proto::LectorLineas::linea: atender(proto::parsear_orden(l.texto(), l.largo())); break;
    case proto::LectorLineas::linea_larga:
      emitir(proto::armar_error(buf, "json_invalido", "linea de mas de 512 bytes"));
      break;
    default: break;
  }
}

// Las órdenes llegan por USB o por BLE; da igual por dónde, se atienden igual.
void leer_ordenes() {
  while (Serial.available() > 0) alimentar(lector, static_cast<char>(Serial.read()));
  ble_gatt::Trozo t;
  while (ble_gatt::sacar(t)) {
    if (t.n == 0) lector_ble = proto::LectorLineas();  // conexión nueva
    for (uint8_t i = 0; i < t.n; i++) alimentar(lector_ble, static_cast<char>(t.d[i]));
  }
}

void iniciar_fase() {
  if (parado || (int32_t)(millis() - no_antes_de) < 0) return;
  bool w = modo != proto::Que::ble, b = modo != proto::Que::wifi;
  Fase f = (w && b) ? (ultima == Fase::wifi ? Fase::ble : Fase::wifi) : (w ? Fase::wifi : Fase::ble);
  ultima = f;
  inicio_fase = millis();
  n_fase = 0;
  bool ok;
  if (f == Fase::wifi) {
    ok = WiFi.scanNetworks(true, true, false, MS_POR_CANAL, canal) != WIFI_SCAN_FAILED;
    if (!ok && canal != 0) {
      // Lo más probable es que el país configurado no permita ese canal (p. ej. 14).
      // Se avisa una vez y se vuelve a recorrer todos, para no repetir el error cada ciclo.
      emitir_error("canal no permitido; vuelvo a canal 0");
      canal = 0;
      return;  // reintenta en el próximo loop()
    }
  } else {
    ble_termino = false;
    bool con_central = ble_gatt::conectado();  // la ventana vale desde este barrido
    escaner->setInterval(con_central ? INTERVALO_BLE_CONECTADO_MS : INTERVALO_BLE_MS);
    escaner->setWindow(con_central ? VENTANA_BLE_CONECTADO_MS : VENTANA_BLE_MS);
    ok = escaner->start(SEG_BLE, al_terminar_ble, false);
  }
  if (ok) {
    fase = f;
  } else {
    emitir_error(f == Fase::wifi ? "no se pudo iniciar el barrido wifi" : "no se pudo iniciar el barrido ble");
    no_antes_de = millis() + ESPERA_REINTENTO_MS;
  }
}

void revisar_wifi() {
  int16_t r = WiFi.scanComplete();
  if (r >= 0) {
    for (int16_t i = 0; i < r; i++) {
      auto *ap = static_cast<wifi_ap_record_t *>(WiFi.getScanInfoByIndex(i));
      if (!ap) continue;
      size_t largo = strnlen(reinterpret_cast<const char *>(ap->ssid), sizeof ap->ssid - 1);
      if (emitir(proto::armar_wifi(buf, ap->bssid, ap->ssid, largo, ap->primary, ap->rssi,
                                   nombre_auth(ap->authmode), millis())))
        n_fase++;
    }
    emitir(proto::armar_fin(buf, "wifi", n_fase, millis() - inicio_fase));
    // Aire para la conexión BLE entre un barrido Wi-Fi y el siguiente.
    if (ble_gatt::conectado()) no_antes_de = millis() + PAUSA_WIFI_CONECTADO_MS;
  } else if (r == WIFI_SCAN_FAILED || millis() - inicio_fase > LIMITE_WIFI_MS) {
    emitir_error("fallo el barrido wifi");
    no_antes_de = millis() + ESPERA_REINTENTO_MS;
  } else {
    return;  // sigue corriendo
  }
  WiFi.scanDelete();
  fase = Fase::libre;
}

void revisar_ble() {
  bool termino = ble_termino;  // leído antes de vaciar: lo encolado antes del fin entra en este barrido
  Aviso a;
  while (xQueueReceive(cola_ble, &a, 0) == pdTRUE) {
    // La MAC gasta su segundo solo si la línea de verdad salió.
    if (fase == Fase::ble && limitador.listo(a.mac, a.ts) &&
        emitir(proto::armar_ble(buf, a.mac, a.name, a.name_len, a.rssi, a.ts))) {
      limitador.anotar(a.mac, a.ts);
      n_fase++;
    }
  }
  if (fase != Fase::ble) return;
  if (!termino && millis() - inicio_fase > SEG_BLE * 1000 + 2000) {
    escaner->stop();  // no avisó el fin a tiempo
    termino = true;
  }
  if (!termino) return;
  emitir(proto::armar_fin(buf, "ble", n_fase, millis() - inicio_fase));
  escaner->clearResults();
  fase = Fase::libre;
}

}  // namespace

void setup() {
  Serial.setTxBufferSize(8192);
  Serial.begin(115200);
  cola_ble = xQueueCreate(32, sizeof(Aviso));

  WiFi.mode(WIFI_STA);  // solo para barrer; nunca se conecta a nada
  WiFi.disconnect();

  BLEDevice::init("deck-radio");  // el nombre que anuncia el servidor GATT
  escaner = BLEDevice::getScan();
  escaner->setAdvertisedDeviceCallbacks(&al_ver_ble, true);  // con duplicados: el límite de 1/s lo pone el limitador
  escaner->setActiveScan(false);                              // pasivo: no manda scan requests
  escaner->setInterval(INTERVALO_BLE_MS);                     // iniciar_fase() lo ajusta si hay un central conectado
  escaner->setWindow(VENTANA_BLE_MS);
  ble_gatt::iniciar();

  emitir(proto::armar_hola(buf, FW, CHIP));
}

void loop() {
  leer_ordenes();
  ble_gatt::bombear();
  revisar_ble();
  if (fase == Fase::wifi) revisar_wifi();
  if (fase == Fase::libre) iniciar_fase();
  if (millis() - ultimo_estado >= CADA_ESTADO_MS) {
    ultimo_estado = millis();
    emitir_estado();
  }
  delay(2);  // deja correr a las tareas de Wi-Fi y BLE
}
