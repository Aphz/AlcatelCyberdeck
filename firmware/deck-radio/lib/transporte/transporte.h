// Lo del transporte BLE que se puede probar en el PC: la cola de salida y el
// largo de cada fragmento. C++ portable, sin Arduino.
// Transporte BLE: docs/PROTOCOLO-RADIO.md
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace transporte {

// MTU ATT que pide el firmware. 247 = PDU de enlace de 251 bytes (extensión de
// largo de datos) menos los 4 bytes de la cabecera L2CAP: cada notificación
// cabe en un solo paquete de radio.
constexpr uint16_t MTU_PREFERIDO = 247;
constexpr uint16_t MTU_MINIMO = 23;  // el de antes de negociar
// Una notificación gasta 3 bytes del MTU (opcode + handle).
constexpr size_t FRAGMENTO_MAX = MTU_PREFERIDO - 3;

// Bytes de datos por notificación con el MTU negociado de la conexión.
size_t largo_fragmento(uint16_t mtu);

// Cola de bytes de salida. Solo entran líneas completas (`empujar` entera o
// nada), así que lo que sale es siempre líneas enteras seguidas, más a lo sumo
// una línea a medio enviar al frente. Los fragmentos no respetan los límites de
// línea: el receptor junta hasta el '\n'. No es segura entre hilos.
class ColaLineas {
 public:
  static constexpr size_t CAPACIDAD = 8192;
  // Encola `n` bytes (una línea con su '\n') o ninguno si no caben.
  bool empujar(const char *linea, size_t n);
  // Copia hasta `max` bytes del frente sin sacarlos; devuelve cuántos.
  size_t copiar(uint8_t *dst, size_t max) const;
  // Saca `n` bytes del frente, una vez entregados.
  void descartar(size_t n);
  void limpiar() { frente_ = 0, usado_ = 0; }
  size_t pendiente() const { return usado_; }

 private:
  uint8_t datos_[CAPACIDAD];
  size_t frente_ = 0, usado_ = 0;
};

}  // namespace transporte
