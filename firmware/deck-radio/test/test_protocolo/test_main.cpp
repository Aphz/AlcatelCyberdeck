// Pruebas de lib/protocolo en el PC: pio test -e native
// Con DECK_RADIO_MUESTRAS=archivo.jsonl, cada línea armada se guarda ahí para
// pasarla por tools/validar_radio.py.
#include <protocolo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include <string>

using namespace proto;

static char buf[TAM_BUF];
static FILE *muestras = nullptr;

// Revisa que la línea termine en '\n', mida lo que dice y la guarda.
static std::string linea(size_t n) {
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_TRUE(n <= MAX_LINEA + 1);
  TEST_ASSERT_EQUAL_size_t(n, strlen(buf));
  TEST_ASSERT_EQUAL_CHAR('\n', buf[n - 1]);
  if (muestras) fwrite(buf, 1, n, muestras);
  return std::string(buf, n - 1);
}

static const uint8_t BSSID[6] = {0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc};
static const uint8_t *u8(const char *s) { return reinterpret_cast<const uint8_t *>(s); }

void setUp() {}
void tearDown() {}

// ---- Mensajes ----

void test_hola_como_el_ejemplo() {
  TEST_ASSERT_EQUAL_STRING(
      "{\"t\":\"hola\",\"v\":1,\"fw\":\"deck-radio 0.1.0\",\"chip\":\"esp32c6\",\"caps\":[\"wifi\",\"ble\"]}",
      linea(armar_hola(buf, "deck-radio 0.1.0", "esp32c6")).c_str());
}

void test_wifi_como_el_ejemplo() {
  TEST_ASSERT_EQUAL_STRING(
      "{\"t\":\"wifi\",\"bssid\":\"12:34:56:78:9a:bc\",\"ssid\":\"casa\",\"ch\":6,\"rssi\":-48,\"auth\":\"wpa2\",\"ts\":15230}",
      linea(armar_wifi(buf, BSSID, u8("casa"), 4, 6, -48, "wpa2", 15230)).c_str());
}

void test_escape_de_cadenas() {
  const char ssid[] = "a\"b\\c\nd\x01" "e\x7f";
  std::string l = linea(armar_wifi(buf, BSSID, u8(ssid), sizeof ssid - 1, 1, -70, "open", 0));
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        l.find("\"ssid\":\"a\\\"b\\\\c\\u000ad\\u0001e\\u007f\""));
}

void test_ssid_utf8_valido_va_tal_cual() {
  const char ssid[] = "ñandú 🐦";
  std::string l = linea(armar_wifi(buf, BSSID, u8(ssid), strlen(ssid), 11, -60, "wpa3", 1));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, l.find("\"ssid\":\"ñandú 🐦\""));
  TEST_ASSERT_EQUAL(std::string::npos, l.find("ssid_hex"));
}

void test_ssid_no_utf8_va_en_hex() {
  const uint8_t ssid[] = {0xff, 'A', 0x00};
  std::string l = linea(armar_wifi(buf, BSSID, ssid, sizeof ssid, 3, -80, "wep", 2));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, l.find("\"ssid\":\"\",\"ssid_hex\":\"ff4100\""));
}

void test_ssid_oculto_vacio() {
  std::string l = linea(armar_wifi(buf, BSSID, u8(""), 0, 14, -90, "wpa2-ent", 3));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, l.find("\"ssid\":\"\",\"ch\":14"));
}

void test_utf8_valido() {
  TEST_ASSERT_TRUE(utf8_valido(u8(""), 0));
  TEST_ASSERT_TRUE(utf8_valido(u8("hola ñ € 🐦"), strlen("hola ñ € 🐦")));
  const uint8_t malos[][4] = {
      {0xff, 0, 0, 0},           // byte imposible
      {0xc3, 0, 0, 0},           // secuencia cortada (len 1)
      {0xc0, 0xaf, 0, 0},        // sobrelargo
      {0xed, 0xa0, 0x80, 0},     // sustituto
      {0xf4, 0x90, 0x80, 0x80},  // pasado de U+10FFFF
      {0x80, 0, 0, 0},           // continuación suelta
  };
  const size_t largos[] = {1, 1, 2, 3, 4, 1};
  for (size_t i = 0; i < sizeof largos / sizeof largos[0]; i++)
    TEST_ASSERT_FALSE_MESSAGE(utf8_valido(malos[i], largos[i]), "debió rechazarse");
}

void test_wifi_rechaza_datos_fuera_del_protocolo() {
  TEST_ASSERT_EQUAL_size_t(0, armar_wifi(buf, BSSID, u8("x"), 1, 0, -50, "wpa2", 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_wifi(buf, BSSID, u8("x"), 1, 15, -50, "wpa2", 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_wifi(buf, BSSID, u8("x"), 1, 6, 0, "wpa2", 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_wifi(buf, BSSID, u8("x"), 1, 6, 5, "wpa2", 0));
}

void test_auth_desconocido_sale_como_otro() {
  std::string l = linea(armar_wifi(buf, BSSID, u8("x"), 1, 6, -50, "wapi", 0));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, l.find("\"auth\":\"otro\""));
}

void test_ble_minusculas_y_nombre() {
  const uint8_t nombre[] = "Reloj \"X\"";
  TEST_ASSERT_EQUAL_STRING(
      "{\"t\":\"ble\",\"mac\":\"c0:ff:ee:00:11:22\",\"name\":\"Reloj \\\"X\\\"\",\"rssi\":-77,\"ts\":15710}",
      linea(armar_ble(buf, "C0:FF:EE:00:11:22", nombre, sizeof nombre - 1, -77, 15710)).c_str());
}

void test_ble_nombre_no_utf8_queda_vacio() {
  const uint8_t nombre[] = {'a', 0xfe};
  std::string l = linea(armar_ble(buf, "c0:ff:ee:00:11:22", nombre, 2, -60, 1));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, l.find("\"name\":\"\""));
}

void test_ble_rechaza_mac_mala_y_rssi() {
  TEST_ASSERT_EQUAL_size_t(0, armar_ble(buf, "c0:ff:ee:00:11", u8(""), 0, -60, 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_ble(buf, "c0-ff-ee-00-11-22", u8(""), 0, -60, 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_ble(buf, "g0:ff:ee:00:11:22", u8(""), 0, -60, 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_ble(buf, "c0:ff:ee:00:11:22", u8(""), 0, 127, 0));
  TEST_ASSERT_EQUAL_size_t(0, armar_ble(buf, "c0:ff:ee:00:11:22", u8(""), 0, 0, 0));
}

void test_fin_estado_ok_error() {
  TEST_ASSERT_EQUAL_STRING("{\"t\":\"fin\",\"tipo\":\"wifi\",\"n\":1,\"ms\":2950}",
                           linea(armar_fin(buf, "wifi", 1, 2950)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "{\"t\":\"estado\",\"escaneo\":\"ambos\",\"canal\":0,\"uptime\":20,\"vbat_mv\":null}",
      linea(armar_estado(buf, "ambos", 0, 20, -1)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "{\"t\":\"estado\",\"escaneo\":\"parado\",\"canal\":11,\"uptime\":5,\"vbat_mv\":3700}",
      linea(armar_estado(buf, "parado", 11, 5, 3700)).c_str());
  TEST_ASSERT_EQUAL_STRING("{\"t\":\"ok\",\"c\":\"canal\"}", linea(armar_ok(buf, "canal")).c_str());
  TEST_ASSERT_EQUAL_STRING("{\"t\":\"error\",\"cod\":\"interno\",\"msg\":\"a\\u0009b\"}",
                           linea(armar_error(buf, "interno", "a\tb")).c_str());
}

void test_limite_512_bytes() {
  // {"t":"error","cod":"interno","msg":"<msg>"} : 38 bytes fijos.
  const size_t fijo = strlen("{\"t\":\"error\",\"cod\":\"interno\",\"msg\":\"\"}");
  std::string msg(MAX_LINEA - fijo, 'x');
  TEST_ASSERT_EQUAL_size_t(MAX_LINEA + 1, armar_error(buf, "interno", msg.c_str()));
  linea(MAX_LINEA + 1);
  msg += 'x';
  TEST_ASSERT_EQUAL_size_t(0, armar_error(buf, "interno", msg.c_str()));
  // Un escape que se corta justo en el borde tampoco sale.
  msg.assign(MAX_LINEA - fijo - 3, 'x');
  msg += '\x01';
  TEST_ASSERT_EQUAL_size_t(0, armar_error(buf, "interno", msg.c_str()));
}

void test_peor_caso_real_cabe() {
  // 32 bytes de control en el SSID (6 bytes c/u escapado) y un nombre BLE largo.
  uint8_t ssid[32];
  memset(ssid, 0x01, sizeof ssid);
  linea(armar_wifi(buf, BSSID, ssid, sizeof ssid, 13, -100, "wpa2-ent", 4294967295u));
  uint8_t nombre[64];
  memset(nombre, '"', sizeof nombre);
  linea(armar_ble(buf, "ff:ff:ff:ff:ff:ff", nombre, sizeof nombre, -128, 4294967295u));
}

// ---- Órdenes ----

static Resultado orden(const char *s) { return parsear_orden(s, strlen(s)); }

static void espera_fallo(const char *s, Fallo f) {
  Resultado r = orden(s);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(nombre_fallo(f), nombre_fallo(r.fallo), s);
  TEST_ASSERT_TRUE_MESSAGE(r.orden == Orden::ninguna, s);
  TEST_ASSERT_TRUE_MESSAGE(strlen(r.msg) > 0, s);
  linea(armar_error(buf, nombre_fallo(r.fallo), r.msg));
}

void test_ordenes_buenas() {
  TEST_ASSERT_TRUE(orden("{\"c\":\"hola\"}").orden == Orden::hola);
  TEST_ASSERT_TRUE(orden("{\"c\":\"parar\"}").orden == Orden::parar);
  TEST_ASSERT_TRUE(orden("{\"c\":\"estado\"}").orden == Orden::estado);
  Resultado r = orden("{\"c\":\"escanear\",\"que\":\"wifi\"}");
  TEST_ASSERT_TRUE(r.orden == Orden::escanear && r.que == Que::wifi);
  r = orden("{\"que\":\"ble\",\"c\":\"escanear\"}");
  TEST_ASSERT_TRUE(r.orden == Orden::escanear && r.que == Que::ble);
  r = orden(" { \"c\" : \"escanear\" , \"que\" : \"ambos\" } \r");
  TEST_ASSERT_TRUE(r.orden == Orden::escanear && r.que == Que::ambos);
  r = orden("{\"c\":\"canal\",\"n\":0}");
  TEST_ASSERT_TRUE(r.orden == Orden::canal && r.n == 0);
  r = orden("{\"c\":\"canal\",\"n\":14}");
  TEST_ASSERT_TRUE(r.orden == Orden::canal && r.n == 14);
  // Campos de más, anidados o no, se ignoran.
  r = orden("{\"id\":7,\"c\":\"hola\",\"x\":[1,{\"a\":null,\"b\":\"}\"}],\"y\":true,\"z\":-1.5e3}");
  TEST_ASSERT_TRUE(r.orden == Orden::hola && r.fallo == Fallo::ninguno);
  TEST_ASSERT_EQUAL_STRING("canal", nombre_orden(Orden::canal));
}

void test_linea_en_blanco_se_ignora() {
  Resultado r = orden("  \r");
  TEST_ASSERT_TRUE(r.orden == Orden::ninguna && r.fallo == Fallo::ninguno);
}

void test_ordenes_malas() {
  espera_fallo("hola", Fallo::json_invalido);
  espera_fallo("{", Fallo::json_invalido);
  espera_fallo("[1]", Fallo::json_invalido);
  espera_fallo("{\"c\":\"hola\"", Fallo::json_invalido);
  espera_fallo("{\"c\":\"hola\"}x", Fallo::json_invalido);
  espera_fallo("{\"c\":\"hola\",}", Fallo::json_invalido);
  espera_fallo("{\"c\":\"ho\nla\"}", Fallo::json_invalido);
  espera_fallo("{\"c\":\"canal\",\"n\":01}", Fallo::json_invalido);
  espera_fallo("{\"c\":tru}", Fallo::json_invalido);
  espera_fallo("{}", Fallo::orden_invalida);
  espera_fallo("{\"c\":1}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"bailar\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"una orden con un nombre muy largo\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"escanear\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"escanear\",\"que\":\"todo\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"escanear\",\"que\":1}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"canal\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"canal\",\"n\":\"5\"}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"canal\",\"n\":1.5}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"canal\",\"n\":1e1}", Fallo::orden_invalida);
  espera_fallo("{\"c\":\"canal\",\"n\":15}", Fallo::fuera_de_rango);
  espera_fallo("{\"c\":\"canal\",\"n\":-1}", Fallo::fuera_de_rango);
  espera_fallo("{\"c\":\"canal\",\"n\":99999999999999999999}", Fallo::fuera_de_rango);
}

// ---- Lector de líneas y limitador ----

static int alimentar(LectorLineas &l, const std::string &s, std::string *ultima, int *largas) {
  int lineas = 0;
  for (char c : s) {
    LectorLineas::Evento e = l.agregar(c);
    if (e == LectorLineas::linea) {
      lineas++;
      *ultima = std::string(l.texto(), l.largo());
    } else if (e == LectorLineas::linea_larga) {
      (*largas)++;
    }
  }
  return lineas;
}

void test_lector_lineas() {
  LectorLineas l;
  std::string ultima;
  int largas = 0;
  TEST_ASSERT_EQUAL(2, alimentar(l, "{\"c\":\"hola\"}\n{\"c\":\"parar\"}\n", &ultima, &largas));
  TEST_ASSERT_EQUAL_STRING("{\"c\":\"parar\"}", ultima.c_str());
  // Justo 512 bytes pasa; 513 se descarta entera, con un solo aviso.
  TEST_ASSERT_EQUAL(1, alimentar(l, std::string(MAX_LINEA, 'a') + "\n", &ultima, &largas));
  TEST_ASSERT_EQUAL_size_t(MAX_LINEA, ultima.size());
  TEST_ASSERT_EQUAL(0, largas);
  TEST_ASSERT_EQUAL(0, alimentar(l, std::string(2000, 'b') + "\n", &ultima, &largas));
  TEST_ASSERT_EQUAL(1, largas);
  // Y la siguiente vuelve a funcionar.
  TEST_ASSERT_EQUAL(1, alimentar(l, "{\"c\":\"estado\"}\n", &ultima, &largas));
  TEST_ASSERT_EQUAL_STRING("{\"c\":\"estado\"}", ultima.c_str());
}

void test_limitador_una_por_segundo() {
  LimitadorMac lim;
  TEST_ASSERT_TRUE(lim.permitir("c0:ff:ee:00:11:22", 5000));
  TEST_ASSERT_FALSE(lim.permitir("c0:ff:ee:00:11:22", 5999));
  TEST_ASSERT_FALSE(lim.permitir("C0:FF:EE:00:11:22", 5500));  // misma MAC
  TEST_ASSERT_TRUE(lim.permitir("aa:bb:cc:dd:ee:ff", 5500));   // otra MAC no espera
  TEST_ASSERT_TRUE(lim.permitir("c0:ff:ee:00:11:22", 6000));
  // Con el millis() dando la vuelta también funciona.
  TEST_ASSERT_TRUE(lim.permitir("00:00:00:00:00:01", 0xFFFFFF00u));
  TEST_ASSERT_FALSE(lim.permitir("00:00:00:00:00:01", 0x00000100u));
  TEST_ASSERT_TRUE(lim.permitir("00:00:00:00:00:01", 0x00000400u));
}

void test_limitador_lleno_olvida_la_mas_vieja() {
  LimitadorMac lim;
  char mac[18];
  for (unsigned i = 0; i < LimitadorMac::CAPACIDAD; i++) {
    snprintf(mac, sizeof mac, "00:00:00:00:%02x:%02x", i >> 8, i & 0xff);
    TEST_ASSERT_TRUE(lim.permitir(mac, 100 + i));
  }
  // Llena y todas dentro de su segundo: la nueva espera y las de antes siguen limitadas.
  TEST_ASSERT_FALSE(lim.permitir("aa:aa:aa:aa:aa:aa", 500));
  TEST_ASSERT_FALSE(lim.permitir("00:00:00:00:00:00", 500));
  TEST_ASSERT_FALSE(lim.permitir("00:00:00:00:00:00", 1099));
  // Cumplido el segundo de la más vieja (la 00, vista en 100), la nueva entra en su lugar.
  TEST_ASSERT_TRUE(lim.permitir("aa:aa:aa:aa:aa:aa", 1100));
  TEST_ASSERT_FALSE(lim.permitir("aa:aa:aa:aa:aa:aa", 1200));
  // La 01 (vista en 101) sigue limitada hasta 1101.
  TEST_ASSERT_FALSE(lim.permitir("00:00:00:00:00:01", 1100));
}

void test_limitador_no_gasta_si_la_linea_no_sale() {
  LimitadorMac lim;
  const char *m = "c0:ff:ee:00:11:22";
  TEST_ASSERT_TRUE(lim.listo(m, 1000));
  // emitir() botó la línea: no se anota, así que el aviso siguiente puede salir.
  TEST_ASSERT_TRUE(lim.listo(m, 1010));
  lim.anotar(m, 1010);
  TEST_ASSERT_FALSE(lim.listo(m, 1500));
  TEST_ASSERT_TRUE(lim.listo(m, 2010));
}

int main() {
  const char *ruta = getenv("DECK_RADIO_MUESTRAS");
  if (ruta) muestras = fopen(ruta, "wb");
  UNITY_BEGIN();
  RUN_TEST(test_hola_como_el_ejemplo);
  RUN_TEST(test_wifi_como_el_ejemplo);
  RUN_TEST(test_escape_de_cadenas);
  RUN_TEST(test_ssid_utf8_valido_va_tal_cual);
  RUN_TEST(test_ssid_no_utf8_va_en_hex);
  RUN_TEST(test_ssid_oculto_vacio);
  RUN_TEST(test_utf8_valido);
  RUN_TEST(test_wifi_rechaza_datos_fuera_del_protocolo);
  RUN_TEST(test_auth_desconocido_sale_como_otro);
  RUN_TEST(test_ble_minusculas_y_nombre);
  RUN_TEST(test_ble_nombre_no_utf8_queda_vacio);
  RUN_TEST(test_ble_rechaza_mac_mala_y_rssi);
  RUN_TEST(test_fin_estado_ok_error);
  RUN_TEST(test_limite_512_bytes);
  RUN_TEST(test_peor_caso_real_cabe);
  RUN_TEST(test_ordenes_buenas);
  RUN_TEST(test_linea_en_blanco_se_ignora);
  RUN_TEST(test_ordenes_malas);
  RUN_TEST(test_lector_lineas);
  RUN_TEST(test_limitador_una_por_segundo);
  RUN_TEST(test_limitador_lleno_olvida_la_mas_vieja);
  RUN_TEST(test_limitador_no_gasta_si_la_linea_no_sale);
  int r = UNITY_END();
  if (muestras) fclose(muestras);
  return r;
}
