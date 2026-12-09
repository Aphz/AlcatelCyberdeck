// Pruebas de lib/transporte (fragmentación) y del reensamblado de órdenes con
// LectorLineas, que es lo que usa el transporte BLE: pio test -e native
#include <protocolo.h>
#include <stdio.h>
#include <string.h>
#include <transporte.h>
#include <unity.h>

#include <string>
#include <vector>

using namespace transporte;

static ColaLineas cola;  // 8 KB: fuera de la pila

void setUp() { cola.limpiar(); }
void tearDown() {}

// Vacía la cola como lo hace el firmware: fragmentos de `largo_fragmento(mtu)`,
// y revisa que ninguno pase del tope. Devuelve los fragmentos.
static std::vector<std::string> vaciar(uint16_t mtu) {
  std::vector<std::string> frags;
  uint8_t f[FRAGMENTO_MAX];
  while (cola.pendiente() > 0) {
    size_t n = cola.copiar(f, largo_fragmento(mtu));
    TEST_ASSERT_TRUE(n > 0 && n <= largo_fragmento(mtu));
    frags.emplace_back(reinterpret_cast<char *>(f), n);
    cola.descartar(n);
  }
  return frags;
}

static std::string juntar(const std::vector<std::string> &v) {
  std::string s;
  for (auto &x : v) s += x;
  return s;
}

// Lo que haría el host: juntar todo y cortar en cada '\n'.
static std::vector<std::string> lineas_de(const std::string &flujo) {
  std::vector<std::string> v;
  size_t ini = 0, fin;
  while ((fin = flujo.find('\n', ini)) != std::string::npos) {
    v.push_back(flujo.substr(ini, fin - ini));
    ini = fin + 1;
  }
  TEST_ASSERT_EQUAL_size_t(flujo.size(), ini);  // no queda media línea
  return v;
}

void test_largo_fragmento() {
  TEST_ASSERT_EQUAL_size_t(20, largo_fragmento(23));    // antes de negociar
  TEST_ASSERT_EQUAL_size_t(20, largo_fragmento(0));     // basura: se trata como 23
  TEST_ASSERT_EQUAL_size_t(182, largo_fragmento(185));
  TEST_ASSERT_EQUAL_size_t(244, largo_fragmento(247));
  TEST_ASSERT_EQUAL_size_t(244, largo_fragmento(517));  // nunca más que el MTU que pedimos
}

void test_una_linea_de_512_se_parte_y_se_junta() {
  std::string linea(proto::MAX_LINEA, 'x');
  linea += '\n';
  for (uint16_t mtu : {23, 100, 185, 247, 256}) {
    TEST_ASSERT_TRUE(cola.empujar(linea.data(), linea.size()));
    auto frags = vaciar(mtu);
    TEST_ASSERT_EQUAL_size_t((linea.size() + largo_fragmento(mtu) - 1) / largo_fragmento(mtu), frags.size());
    TEST_ASSERT_EQUAL_STRING(linea.c_str(), juntar(frags).c_str());
  }
}

// Líneas reales del protocolo, de punta a punta: armar, encolar, trocear,
// juntar y cortar en '\n' tiene que dar las mismas líneas, con cualquier MTU.
void test_lineas_reales_llegan_iguales() {
  static const uint8_t BSSID[6] = {0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc};
  char buf[proto::TAM_BUF];
  std::vector<std::string> esperadas;
  auto agrega = [&](size_t n) {
    TEST_ASSERT_TRUE(n > 0);
    TEST_ASSERT_TRUE(cola.empujar(buf, n));
    esperadas.emplace_back(buf, n - 1);
  };
  agrega(proto::armar_hola(buf, "deck-radio 0.1.0", "esp32c6"));
  for (int i = 0; i < 20; i++)
    agrega(proto::armar_wifi(buf, BSSID, reinterpret_cast<const uint8_t *>("casa"), 4, 1 + i % 13, -40 - i, "wpa2", 1000 + i));
  agrega(proto::armar_fin(buf, "wifi", 20, 2950));
  agrega(proto::armar_estado(buf, "ambos", 0, 20, -1));
  for (uint16_t mtu : {23, 64, 185, 247}) {
    // se vuelve a llenar la cola con lo mismo en cada vuelta
    cola.limpiar();
    for (auto &l : esperadas) TEST_ASSERT_TRUE(cola.empujar((l + "\n").data(), l.size() + 1));
    auto recibidas = lineas_de(juntar(vaciar(mtu)));
    TEST_ASSERT_EQUAL_size_t(esperadas.size(), recibidas.size());
    for (size_t i = 0; i < esperadas.size(); i++) {
      TEST_ASSERT_EQUAL_STRING(esperadas[i].c_str(), recibidas[i].c_str());
      TEST_ASSERT_TRUE(recibidas[i].size() <= proto::MAX_LINEA);
    }
  }
}

void test_cola_llena_bota_la_linea_entera() {
  std::string linea(500, 'a');
  linea += '\n';  // 501 bytes
  size_t cabe = ColaLineas::CAPACIDAD / linea.size();
  for (size_t i = 0; i < cabe; i++) TEST_ASSERT_TRUE(cola.empujar(linea.data(), linea.size()));
  size_t antes = cola.pendiente();
  // La que no cabe no deja ni un byte.
  std::string grande(ColaLineas::CAPACIDAD, 'b');
  TEST_ASSERT_FALSE(cola.empujar(grande.data(), grande.size()));
  TEST_ASSERT_EQUAL_size_t(antes, cola.pendiente());
  TEST_ASSERT_FALSE(cola.empujar(linea.data(), 0));
  // Y lo que había sale intacto.
  std::string todo = juntar(vaciar(247));
  TEST_ASSERT_EQUAL_size_t(cabe * linea.size(), todo.size());
  for (size_t i = 0; i < cabe; i++) TEST_ASSERT_EQUAL_STRING(linea.c_str(), todo.substr(i * linea.size(), linea.size()).c_str());
}

// El anillo da la vuelta muchas veces sin mezclar bytes.
void test_anillo_da_la_vuelta() {
  std::string flujo_in, flujo_out;
  uint8_t f[FRAGMENTO_MAX];
  for (int i = 0; i < 400; i++) {
    std::string l = "{\"i\":" + std::to_string(i) + std::string(i % 97, 'z') + "}\n";
    if (cola.empujar(l.data(), l.size())) flujo_in += l;
    size_t n = cola.copiar(f, largo_fragmento(23 + (i * 7) % 225));
    flujo_out.append(reinterpret_cast<char *>(f), n);
    cola.descartar(n);
  }
  flujo_out += juntar(vaciar(247));
  TEST_ASSERT_EQUAL_STRING(flujo_in.c_str(), flujo_out.c_str());
}

// Si se cae la conexión a medio enviar, lo pendiente se bota y la conexión
// nueva parte en el borde de una línea.
void test_limpiar_empieza_en_borde_de_linea() {
  std::string l = "{\"t\":\"ok\",\"c\":\"hola\"}\n";
  TEST_ASSERT_TRUE(cola.empujar(l.data(), l.size()));
  uint8_t f[8];
  cola.descartar(cola.copiar(f, sizeof f));  // salió un trozo
  cola.limpiar();
  TEST_ASSERT_EQUAL_size_t(0, cola.pendiente());
  TEST_ASSERT_TRUE(cola.empujar(l.data(), l.size()));
  TEST_ASSERT_EQUAL_STRING(l.c_str(), juntar(vaciar(23)).c_str());
}

// ---- Reensamblado de órdenes (lo que escribe el host en la característica) ----

// Alimenta `datos` en escrituras de `trozo` bytes; devuelve las órdenes leídas.
static std::vector<std::string> leer_en_trozos(proto::LectorLineas &lector, const std::string &datos, size_t trozo,
                                               int *largas = nullptr) {
  std::vector<std::string> v;
  for (size_t i = 0; i < datos.size(); i += trozo)
    for (size_t k = i; k < i + trozo && k < datos.size(); k++) {
      auto e = lector.agregar(datos[k]);
      if (e == proto::LectorLineas::linea) v.emplace_back(lector.texto(), lector.largo());
      if (e == proto::LectorLineas::linea_larga && largas) (*largas)++;
    }
  return v;
}

void test_orden_partida_en_tres_escrituras() {
  proto::LectorLineas lector;
  const std::string cmd = "{\"c\":\"escanear\",\"que\":\"ble\"}\n";
  size_t t = (cmd.size() + 2) / 3;
  auto v = leer_en_trozos(lector, cmd, t);
  TEST_ASSERT_EQUAL_size_t(1, v.size());
  TEST_ASSERT_EQUAL_STRING("{\"c\":\"escanear\",\"que\":\"ble\"}", v[0].c_str());
  auto r = proto::parsear_orden(v[0].data(), v[0].size());
  TEST_ASSERT_TRUE(r.orden == proto::Orden::escanear && r.que == proto::Que::ble);
}

void test_dos_ordenes_en_una_escritura() {
  proto::LectorLineas lector;
  auto v = leer_en_trozos(lector, "{\"c\":\"hola\"}\n{\"c\":\"estado\"}\n", 244);
  TEST_ASSERT_EQUAL_size_t(2, v.size());
  TEST_ASSERT_TRUE(proto::parsear_orden(v[0].data(), v[0].size()).orden == proto::Orden::hola);
  TEST_ASSERT_TRUE(proto::parsear_orden(v[1].data(), v[1].size()).orden == proto::Orden::estado);
}

void test_cualquier_troceo_da_las_mismas_ordenes() {
  const std::string todo = "{\"c\":\"hola\"}\r\n{\"c\":\"canal\",\"n\":11}\n\n{\"c\":\"parar\"}\n";
  proto::LectorLineas ref;
  auto esperado = leer_en_trozos(ref, todo, todo.size());
  for (size_t t = 1; t <= 20; t++) {
    proto::LectorLineas lector;
    TEST_ASSERT_TRUE(leer_en_trozos(lector, todo, t) == esperado);
  }
}

void test_orden_larga_se_avisa_una_vez_y_se_recupera() {
  proto::LectorLineas lector;
  int largas = 0;
  std::string dato(600, 'x');
  auto v = leer_en_trozos(lector, dato + "\n{\"c\":\"hola\"}\n", 20, &largas);
  TEST_ASSERT_EQUAL_INT(1, largas);
  TEST_ASSERT_EQUAL_size_t(1, v.size());
  TEST_ASSERT_EQUAL_STRING("{\"c\":\"hola\"}", v[0].c_str());
}

// Conexión nueva: se parte con un lector limpio, sin restos de la anterior.
void test_lector_nuevo_olvida_media_orden() {
  proto::LectorLineas lector;
  leer_en_trozos(lector, "{\"c\":\"pa", 4);
  lector = proto::LectorLineas();
  auto v = leer_en_trozos(lector, "{\"c\":\"hola\"}\n", 4);
  TEST_ASSERT_EQUAL_size_t(1, v.size());
  TEST_ASSERT_EQUAL_STRING("{\"c\":\"hola\"}", v[0].c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_largo_fragmento);
  RUN_TEST(test_una_linea_de_512_se_parte_y_se_junta);
  RUN_TEST(test_lineas_reales_llegan_iguales);
  RUN_TEST(test_cola_llena_bota_la_linea_entera);
  RUN_TEST(test_anillo_da_la_vuelta);
  RUN_TEST(test_limpiar_empieza_en_borde_de_linea);
  RUN_TEST(test_orden_partida_en_tres_escrituras);
  RUN_TEST(test_dos_ordenes_en_una_escritura);
  RUN_TEST(test_cualquier_troceo_da_las_mismas_ordenes);
  RUN_TEST(test_orden_larga_se_avisa_una_vez_y_se_recupera);
  RUN_TEST(test_lector_nuevo_olvida_media_orden);
  return UNITY_END();
}
