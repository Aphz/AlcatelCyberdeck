// Transporte BLE GATT de deck-radio: la tablet escribe órdenes en una
// característica y la C6 le entrega las mismas líneas JSON por notificaciones.
// Servicio, seguridad y coexistencia: docs/PROTOCOLO-RADIO.md (Transporte BLE).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <transporte.h>

namespace ble_gatt {

// Lo que el central escribió en la característica de órdenes, tal cual llegó.
// n == 0 marca una conexión nueva: hay que olvidar lo que estaba a medias.
struct Trozo {
  uint8_t n;
  uint8_t d[transporte::FRAGMENTO_MAX];
};

// Crea el servicio y empieza a anunciar. Va después de BLEDevice::init().
void iniciar();
// Hay un central conectado.
bool conectado();
// Hay un central conectado, cifrado, vinculado y suscrito: se le puede mandar.
bool activo();
// Deja una línea (con su '\n') en la cola de salida: entera o nada.
bool encolar(const char *linea, size_t n);
// Siguiente escritura del central, si hay. Solo desde loop().
bool sacar(Trozo &t);
// Manda lo encolado, fragmentado según el MTU, y mantiene anuncio y parámetros
// de conexión. Se llama en cada vuelta de loop().
void bombear();

}  // namespace ble_gatt
