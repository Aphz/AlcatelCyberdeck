#include "transporte.h"

namespace transporte {

size_t largo_fragmento(uint16_t mtu) {
  if (mtu < MTU_MINIMO) mtu = MTU_MINIMO;
  size_t n = mtu - 3;
  return n < FRAGMENTO_MAX ? n : FRAGMENTO_MAX;
}

bool ColaLineas::empujar(const char *linea, size_t n) {
  if (n == 0 || n > CAPACIDAD - usado_) return false;
  size_t fin = (frente_ + usado_) % CAPACIDAD;
  for (size_t i = 0; i < n; i++) datos_[(fin + i) % CAPACIDAD] = static_cast<uint8_t>(linea[i]);
  usado_ += n;
  return true;
}

size_t ColaLineas::copiar(uint8_t *dst, size_t max) const {
  size_t n = usado_ < max ? usado_ : max;
  for (size_t i = 0; i < n; i++) dst[i] = datos_[(frente_ + i) % CAPACIDAD];
  return n;
}

void ColaLineas::descartar(size_t n) {
  if (n > usado_) n = usado_;
  frente_ = (frente_ + n) % CAPACIDAD;
  usado_ -= n;
}

}  // namespace transporte
