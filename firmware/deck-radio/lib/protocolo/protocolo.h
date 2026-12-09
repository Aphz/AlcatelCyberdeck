// Protocolo deck-radio v1 (docs/PROTOCOLO-RADIO.md): armado de mensajes y
// lectura de órdenes. C++ portable, sin Arduino, para probarlo en el PC.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace proto {

// Largo máximo de una línea JSON, sin contar el '\n' final.
constexpr size_t MAX_LINEA = 512;
// Tamaño del buffer de salida: línea + '\n' + '\0'.
constexpr size_t TAM_BUF = MAX_LINEA + 2;

// Cada armar_* deja en `buf` (de TAM_BUF bytes) una línea JSON terminada en
// '\n' y devuelve su largo con el '\n'. Devuelve 0 y no hay que emitir nada si
// la línea no cabe en MAX_LINEA o si un dato viola el protocolo (rssi >= 0,
// canal fuera de 1..14, MAC mal formada).
size_t armar_hola(char *buf, const char *fw, const char *chip);
// `ssid` son bytes crudos (pueden no ser UTF-8). `auth` fuera del conjunto
// del protocolo sale como "otro". `bssid` son 6 bytes.
size_t armar_wifi(char *buf, const uint8_t bssid[6], const uint8_t *ssid, size_t ssid_len,
                  int ch, int rssi, const char *auth, uint32_t ts);
// `mac` en texto "aa:bb:cc:dd:ee:ff" (sale en minúsculas). Un nombre que no
// sea UTF-8 válido sale vacío: el protocolo no tiene hexadecimal para BLE.
size_t armar_ble(char *buf, const char *mac, const uint8_t *name, size_t name_len, int rssi,
                 uint32_t ts);
size_t armar_fin(char *buf, const char *tipo, uint32_t n, uint32_t ms);
// `vbat_mv` < 0 sale como null (no hay divisor conectado).
size_t armar_estado(char *buf, const char *escaneo, int canal, uint32_t uptime_s, int vbat_mv);
size_t armar_ok(char *buf, const char *c);
size_t armar_error(char *buf, const char *cod, const char *msg);

// true si los `len` bytes son UTF-8 válido (sin sobrelargos ni sustitutos).
bool utf8_valido(const uint8_t *s, size_t len);

// ---- Órdenes del host ----

enum class Orden { ninguna, hola, escanear, parar, canal, estado };
enum class Que { wifi, ble, ambos };
enum class Fallo { ninguno, orden_invalida, json_invalido, fuera_de_rango };

struct Resultado {
  Orden orden = Orden::ninguna;
  Que que = Que::ambos;  // solo para escanear
  int n = 0;             // solo para canal
  Fallo fallo = Fallo::ninguno;
  const char *msg = "";  // detalle para el campo msg de `error`
};

Resultado parsear_orden(const char *linea, size_t len);
const char *nombre_fallo(Fallo f);  // "orden_invalida", etc.
const char *nombre_orden(Orden o);  // "hola", "escanear", etc.

// Junta bytes del puerto en líneas. Una línea de más de MAX_LINEA bytes se
// descarta entera (hasta su '\n') y se avisa una sola vez.
class LectorLineas {
 public:
  enum Evento { nada, linea, linea_larga };
  // Agrega un byte. Con `linea`, la orden está en texto()/largo().
  Evento agregar(char c);
  const char *texto() const { return buf_; }
  size_t largo() const { return n_; }

 private:
  char buf_[MAX_LINEA + 1] = {};
  size_t n_ = 0;
  bool descartando_ = false;
  bool lista_ = false;
};

// Deja pasar a lo más una línea por segundo por MAC. Recuerda CAPACIDAD MAC;
// con la tabla llena olvida la vista hace más tiempo, pero solo si ya pasó su
// segundo. Si no, la MAC nueva espera.
class LimitadorMac {
 public:
  static constexpr size_t CAPACIDAD = 128;
  // listo() solo consulta; anotar() gasta el segundo de la MAC. Se separan
  // para no gastarlo cuando la línea no alcanzó a salir por el puerto.
  bool listo(const char *mac, uint32_t ahora_ms) { return lugar(mac, ahora_ms) != nullptr; }
  void anotar(const char *mac, uint32_t ahora_ms);
  bool permitir(const char *mac, uint32_t ahora_ms);  // listo() + anotar()

 private:
  struct Entrada {
    char mac[18];
    uint32_t ultimo;
    bool usada;
  };
  Entrada tabla_[CAPACIDAD] = {};
  // Casilla que le toca a la MAC ahora, o nullptr si tiene que esperar.
  Entrada *lugar(const char *mac, uint32_t ahora_ms);
};

}  // namespace proto
