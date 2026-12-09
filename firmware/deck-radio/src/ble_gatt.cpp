#include "ble_gatt.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include <host/ble_att.h>
#include <host/ble_gatt.h>
#include <host/ble_hs_mbuf.h>

namespace ble_gatt {
namespace {

// UUID propios, generados al azar para este proyecto.
constexpr const char *UUID_SERVICIO = "cb1d6174-6fdd-4bfe-ada2-b4e54dcbab59";
constexpr const char *UUID_ORDENES = "6c01e66c-392f-48e5-9db5-2d5089bed7f1";  // el central escribe
constexpr const char *UUID_DATOS = "4a4f001d-cdce-4ef4-ad50-bd13096b4b8c";    // la C6 notifica

// Intervalos y ventanas (por qué: docs/PROTOCOLO-RADIO.md, "Coexistencia").
constexpr uint16_t ANUNCIO_MIN = 160;   // 100 ms (unidades de 0,625 ms)
constexpr uint16_t ANUNCIO_MAX = 240;   // 150 ms
constexpr uint16_t CONN_MIN = 24;       // 30 ms (unidades de 1,25 ms)
constexpr uint16_t CONN_MAX = 40;       // 50 ms
constexpr uint16_t CONN_LATENCIA = 0;   // sin saltarse eventos: las órdenes responden rápido
constexpr uint16_t CONN_TIMEOUT = 600;  // 6 s (unidades de 10 ms): más que un barrido Wi-Fi entero
constexpr uint32_t PEDIR_PARAMS_TRAS_MS = 1500;  // desde que conecta: ya sin la prisa del primer intercambio
constexpr uint32_t REVISAR_ANUNCIO_MS = 500;
// Ritmo de salida: a lo más FRAGS_POR_PASO notificaciones cada PASO_MS (cerca de
// un intervalo de conexión), para no llenar los buffers del host con lo que la
// radio todavía no despachó. Con un buffer lleno (ENOMEM) se espera REINTENTO_MS.
constexpr uint32_t PASO_MS = 30;
constexpr int FRAGS_POR_PASO = 3;
constexpr uint32_t REINTENTO_MS = 100;

constexpr uint16_t SIN_CONEXION = BLE_HS_CONN_HANDLE_NONE;

BLEServer *servidor = nullptr;
BLECharacteristic *car_datos = nullptr;
QueueHandle_t cola_ordenes;  // Trozo: del host de NimBLE a loop()

// Estado que cambian los callbacks (tarea del host de NimBLE) y lee loop().
volatile uint16_t conn = SIN_CONEXION;
volatile bool suscrito = false;  // se suscribió ya cifrado
volatile bool seguro = false;    // pairing completo y vinculado
volatile bool limpiar_pendiente = false;
volatile uint32_t t_conexion = 0;

// Solo de loop().
transporte::ColaLineas cola;
bool params_pedidos = false;
uint32_t t_anuncio = 0, proximo_envio = 0;

// Lo que cambió en el host se aplica aquí, en loop(): la cola es de loop().
void sincronizar() {
  if (!limpiar_pendiente) return;
  limpiar_pendiente = false;
  cola.limpiar();  // la conexión que sigue parte en el borde de una línea
  params_pedidos = false;
}

class AlServidor : public BLEServerCallbacks {
  void onConnect(BLEServer *, ble_gap_conn_desc *d) override {
    if (conn != SIN_CONEXION) {  // una conexión a la vez: la segunda se corta
      servidor->disconnect(d->conn_handle);
      return;
    }
    suscrito = false;
    seguro = false;
    t_conexion = millis();
    limpiar_pendiente = true;
    conn = d->conn_handle;
    Trozo marca = {};
    xQueueSend(cola_ordenes, &marca, 0);
  }
  void onDisconnect(BLEServer *, ble_gap_conn_desc *d) override {
    if (d->conn_handle != conn) return;  // era la segunda, la que se cortó
    conn = SIN_CONEXION;
    suscrito = false;
    seguro = false;
    limpiar_pendiente = true;
  }
} al_servidor;

class AlCaracteristicas : public BLECharacteristicCallbacks {
  // Corre en la tarea del host: solo copia a la cola, loop() hace el resto.
  void onWrite(BLECharacteristic *c, ble_gap_conn_desc *d) override {
    if (d->conn_handle != conn || !d->sec_state.encrypted) return;  // el permiso ENC ya lo exige
    const uint8_t *p = c->getData();
    for (size_t falta = c->getLength(); falta > 0;) {
      Trozo t;
      t.n = falta < sizeof t.d ? falta : sizeof t.d;
      memcpy(t.d, p, t.n);
      xQueueSend(cola_ordenes, &t, 0);  // cola llena: se pierde; el host reintenta o recibe error de JSON
      p += t.n;
      falta -= t.n;
    }
  }
  void onSubscribe(BLECharacteristic *, ble_gap_conn_desc *d, uint16_t valor) override {
    if (d->conn_handle != conn) return;
    if (valor == 0) limpiar_pendiente = true;
    suscrito = valor != 0;  // activo() exige además `seguro`: a un enlace sin cifrar nunca sale nada
  }
} al_car;

class AlSeguridad : public BLESecurityCallbacks {
  // Cuando termina el pairing, o se restaura la clave de un vínculo guardado.
  void onAuthenticationComplete(ble_gap_conn_desc *d, int estado) override {
    if (d->conn_handle != conn) return;
    if (estado == 0 && d->sec_state.encrypted && d->sec_state.bonded)
      seguro = true;
    else
      servidor->disconnect(d->conn_handle);  // sin cifrar o sin vincular no se atiende
  }
} al_seguridad;

}  // namespace

void iniciar() {
  cola_ordenes = xQueueCreate(8, sizeof(Trozo));
  BLEDevice::setMTU(transporte::MTU_PREFERIDO);

  // Vinculación (bonding) con Secure Connections y Just Works: sin pantalla ni
  // teclado no hay forma de comparar un código. No protege de un intermediario
  // en el primer emparejamiento (ver el documento del protocolo).
  BLESecurity::setCapability(ESP_IO_CAP_NONE);
  BLESecurity::setAuthenticationMode(true, false, true);
  BLEDevice::setSecurityCallbacks(&al_seguridad);

  servidor = BLEDevice::createServer();
  servidor->setCallbacks(&al_servidor);
  BLEService *svc = servidor->createService(UUID_SERVICIO);
  // Escribir y suscribirse exigen enlace cifrado; sin él, ATT responde "cifrado insuficiente".
  BLECharacteristic *ordenes = svc->createCharacteristic(
      UUID_ORDENES, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR |
                        BLECharacteristic::PROPERTY_WRITE_ENC);
  ordenes->setCallbacks(&al_car);
  car_datos = svc->createCharacteristic(
      UUID_DATOS, BLECharacteristic::PROPERTY_NOTIFY | BLE_GATT_CHR_F_NOTIFY_INDICATE_ENC);
  car_datos->setCallbacks(&al_car);
  svc->start();

  // En el paquete de anuncio van los flags y el UUID del servicio (21 de 31
  // bytes); el nombre no cabe y la librería lo manda en la respuesta al escaneo.
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(UUID_SERVICIO);
  adv->setScanResponse(true);
  adv->setMinInterval(ANUNCIO_MIN);
  adv->setMaxInterval(ANUNCIO_MAX);
  BLEDevice::startAdvertising();
}

bool conectado() { return conn != SIN_CONEXION; }

bool activo() { return conn != SIN_CONEXION && suscrito && seguro; }

bool encolar(const char *linea, size_t n) {
  sincronizar();
  return activo() && cola.empujar(linea, n);
}

bool sacar(Trozo &t) { return xQueueReceive(cola_ordenes, &t, 0) == pdTRUE; }

void bombear() {
  sincronizar();
  uint32_t ahora = millis();
  uint16_t c = conn;

  // El anuncio lo manejo yo, no la librería: solo mientras no hay conexión.
  if (ahora - t_anuncio >= REVISAR_ANUNCIO_MS) {
    t_anuncio = ahora;
    bool anunciando = BLEDevice::getAdvertising()->isAdvertising();
    if (c == SIN_CONEXION && !anunciando) BLEDevice::startAdvertising();
    if (c != SIN_CONEXION && anunciando) BLEDevice::stopAdvertising();
  }
  if (c == SIN_CONEXION) return;

  // Se piden sin esperar al emparejamiento ni a la suscripción: los barridos
  // Wi-Fi siguen corriendo y hasta que el central acepte rige el timeout suyo.
  if (!params_pedidos && ahora - t_conexion >= PEDIR_PARAMS_TRAS_MS) {
    params_pedidos = true;
    servidor->requestConnParams(c, CONN_MIN, CONN_MAX, CONN_LATENCIA, CONN_TIMEOUT);
  }
  if (!activo()) return;

  if ((int32_t)(ahora - proximo_envio) < 0) return;
  proximo_envio = ahora + PASO_MS;
  for (int i = 0; i < FRAGS_POR_PASO && cola.pendiente() > 0; i++) {
    uint8_t f[transporte::FRAGMENTO_MAX];
    size_t n = cola.copiar(f, transporte::largo_fragmento(ble_att_mtu(c)));  // el MTU de ahora
    os_mbuf *om = ble_hs_mbuf_from_flat(f, n);
    // notify_custom se queda con `om` pase lo que pase. Si falla, el trozo
    // sigue en la cola y se reintenta: nunca se salta uno a media línea.
    if (!om || ble_gatts_notify_custom(c, car_datos->getHandle(), om) != 0) {
      proximo_envio = ahora + REINTENTO_MS;
      break;
    }
    cola.descartar(n);
  }
}

}  // namespace ble_gatt
