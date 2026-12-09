#include "protocolo.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace proto {
namespace {

// Escribe JSON en el buffer sin pasarse de MAX_LINEA; si algo no cabe, `ok`
// queda en false y cerrar() devuelve 0.
struct Escritor {
  char *buf;
  size_t n = 0;
  bool ok = true;

  explicit Escritor(char *b) : buf(b) { byte('{'); }

  void byte(char c) {
    if (n < MAX_LINEA)
      buf[n++] = c;
    else
      ok = false;
  }
  void txt(const char *s) {
    while (*s) byte(*s++);
  }
  void entero(long long v) {
    char t[24];
    snprintf(t, sizeof t, "%lld", v);
    txt(t);
  }
  // Cadena JSON; los bytes ya tienen que ser UTF-8 válido.
  void cadena(const uint8_t *s, size_t len) {
    byte('"');
    for (size_t i = 0; i < len; i++) {
      uint8_t c = s[i];
      if (c == '"' || c == '\\') {
        byte('\\');
        byte(static_cast<char>(c));
      } else if (c < 0x20 || c == 0x7f) {
        char t[8];
        snprintf(t, sizeof t, "\\u%04x", c);
        txt(t);
      } else {
        byte(static_cast<char>(c));
      }
    }
    byte('"');
  }
  void cadena(const char *s) { cadena(reinterpret_cast<const uint8_t *>(s), strlen(s)); }
  void campo(const char *k) {
    if (n > 1) byte(',');
    byte('"');
    txt(k);
    txt("\":");
  }
  void mac(const uint8_t m[6]) {
    char t[20];
    snprintf(t, sizeof t, "\"%02x:%02x:%02x:%02x:%02x:%02x\"", m[0], m[1], m[2], m[3], m[4], m[5]);
    txt(t);
  }
  size_t cerrar() {
    byte('}');
    if (!ok) return 0;
    buf[n++] = '\n';  // cabe: el buffer mide MAX_LINEA + 2
    buf[n] = '\0';
    return n;
  }
};

// Lee "aa:bb:cc:dd:ee:ff" (mayúsculas o minúsculas) a 6 bytes.
bool leer_mac(const char *s, uint8_t out[6]) {
  if (strlen(s) != 17) return false;
  for (int i = 0; i < 6; i++) {
    uint8_t v = 0;
    for (int k = 0; k < 2; k++) {
      char c = s[i * 3 + k];
      v <<= 4;
      if (c >= '0' && c <= '9')
        v |= c - '0';
      else if (c >= 'a' && c <= 'f')
        v |= c - 'a' + 10;
      else if (c >= 'A' && c <= 'F')
        v |= c - 'A' + 10;
      else
        return false;
    }
    if (i < 5 && s[i * 3 + 2] != ':') return false;
    out[i] = v;
  }
  return true;
}

// ---- Lector mínimo de JSON para las órdenes ----
struct Lector {
  const char *p, *fin;

  void ws() {
    while (p < fin && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
  }
  bool ve(char c) {
    ws();
    if (p < fin && *p == c) {
      p++;
      return true;
    }
    return false;
  }
  static bool hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
  }
  // Lee una cadena. Si `out` no es nulo guarda hasta cap-1 bytes; si no cabe,
  // deja "?" (ningún valor válido del protocolo es "?").
  bool cadena(char *out, size_t cap) {
    if (p >= fin || *p != '"') return false;
    p++;
    size_t n = 0;
    while (p < fin) {
      unsigned char c = static_cast<unsigned char>(*p++);
      if (c == '"') {
        if (out) {
          if (n >= cap) n = 0, out[n++] = '?';
          out[n] = '\0';
        }
        return true;
      }
      if (c < 0x20) return false;
      if (c == '\\') {
        if (p >= fin) return false;
        char e = *p++;
        switch (e) {
          case '"': case '\\': case '/': c = e; break;
          case 'b': c = '\b'; break;
          case 'f': c = '\f'; break;
          case 'n': c = '\n'; break;
          case 'r': c = '\r'; break;
          case 't': c = '\t'; break;
          case 'u':
            for (int i = 0; i < 4; i++)
              if (p >= fin || !hex(*p++)) return false;
            c = '?';  // ninguna orden usa caracteres fuera de ASCII
            break;
          default: return false;
        }
      }
      if (out && n + 1 < cap) out[n] = static_cast<char>(c);
      n++;
    }
    return false;  // sin comilla de cierre
  }
  static bool digito(char c) { return c >= '0' && c <= '9'; }
  bool numero(bool *entero, long *valor) {
    bool neg = false;
    long v = 0;
    if (p < fin && *p == '-') neg = true, p++;
    if (p >= fin || !digito(*p)) return false;
    if (*p == '0') {
      p++;
    } else {
      while (p < fin && digito(*p)) {
        if (v < 1000000) v = v * 10 + (*p - '0');  // tope: basta para saber que está fuera de rango
        p++;
      }
    }
    *entero = true;
    if (p < fin && *p == '.') {
      p++;
      if (p >= fin || !digito(*p)) return false;
      while (p < fin && digito(*p)) p++;
      *entero = false;
    }
    if (p < fin && (*p == 'e' || *p == 'E')) {
      p++;
      if (p < fin && (*p == '+' || *p == '-')) p++;
      if (p >= fin || !digito(*p)) return false;
      while (p < fin && digito(*p)) p++;
      *entero = false;
    }
    *valor = neg ? -v : v;
    return true;
  }
  bool literal(const char *s) {
    size_t n = strlen(s);
    if (static_cast<size_t>(fin - p) < n || memcmp(p, s, n) != 0) return false;
    p += n;
    return true;
  }
  // Salta cualquier valor JSON (campos que no usamos).
  bool valor(int prof) {
    ws();
    if (p >= fin) return false;
    char c = *p;
    if (c == '"') return cadena(nullptr, 0);
    if (c == '{' || c == '[') {
      if (prof > 8) return false;
      char cierre = c == '{' ? '}' : ']';
      p++;
      if (ve(cierre)) return true;
      do {
        if (c == '{') {
          ws();
          if (!cadena(nullptr, 0) || !ve(':')) return false;
        }
        if (!valor(prof + 1)) return false;
      } while (ve(','));
      return ve(cierre);
    }
    if (c == 't') return literal("true");
    if (c == 'f') return literal("false");
    if (c == 'n') return literal("null");
    bool e;
    long v;
    return numero(&e, &v);
  }
};

const char *const AUTH_VALIDOS[] = {"open", "wep", "wpa", "wpa2", "wpa3", "wpa2-ent", "otro"};

}  // namespace

bool utf8_valido(const uint8_t *s, size_t len) {
  static const uint32_t MINIMO[4] = {0, 0x80, 0x800, 0x10000};
  size_t i = 0;
  while (i < len) {
    uint8_t c = s[i];
    size_t extra;
    uint32_t cp;
    if (c < 0x80) {
      i++;
      continue;
    } else if ((c & 0xE0) == 0xC0) {
      extra = 1, cp = c & 0x1F;
    } else if ((c & 0xF0) == 0xE0) {
      extra = 2, cp = c & 0x0F;
    } else if ((c & 0xF8) == 0xF0) {
      extra = 3, cp = c & 0x07;
    } else {
      return false;
    }
    if (len - i <= extra) return false;
    for (size_t k = 1; k <= extra; k++) {
      if ((s[i + k] & 0xC0) != 0x80) return false;
      cp = (cp << 6) | (s[i + k] & 0x3F);
    }
    if (cp < MINIMO[extra] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
    i += 1 + extra;
  }
  return true;
}

size_t armar_hola(char *buf, const char *fw, const char *chip) {
  Escritor e(buf);
  e.campo("t"), e.cadena("hola");
  e.campo("v"), e.entero(1);
  e.campo("fw"), e.cadena(fw);
  e.campo("chip"), e.cadena(chip);
  e.campo("caps"), e.txt("[\"wifi\",\"ble\"]");
  return e.cerrar();
}

size_t armar_wifi(char *buf, const uint8_t bssid[6], const uint8_t *ssid, size_t ssid_len, int ch,
                  int rssi, const char *auth, uint32_t ts) {
  if (ch < 1 || ch > 14 || rssi >= 0) return 0;
  bool auth_ok = false;
  for (const char *a : AUTH_VALIDOS) auth_ok = auth_ok || strcmp(a, auth) == 0;
  Escritor e(buf);
  e.campo("t"), e.cadena("wifi");
  e.campo("bssid"), e.mac(bssid);
  e.campo("ssid");
  if (utf8_valido(ssid, ssid_len)) {
    e.cadena(ssid, ssid_len);
  } else {
    e.cadena("");
    e.campo("ssid_hex");
    e.byte('"');
    for (size_t i = 0; i < ssid_len; i++) {
      char t[3];
      snprintf(t, sizeof t, "%02x", ssid[i]);
      e.txt(t);
    }
    e.byte('"');
  }
  e.campo("ch"), e.entero(ch);
  e.campo("rssi"), e.entero(rssi);
  e.campo("auth"), e.cadena(auth_ok ? auth : "otro");
  e.campo("ts"), e.entero(ts);
  return e.cerrar();
}

size_t armar_ble(char *buf, const char *mac, const uint8_t *name, size_t name_len, int rssi,
                 uint32_t ts) {
  uint8_t m[6];
  if (rssi >= 0 || !leer_mac(mac, m)) return 0;
  if (!utf8_valido(name, name_len)) name_len = 0;
  Escritor e(buf);
  e.campo("t"), e.cadena("ble");
  e.campo("mac"), e.mac(m);
  e.campo("name"), e.cadena(name, name_len);
  e.campo("rssi"), e.entero(rssi);
  e.campo("ts"), e.entero(ts);
  return e.cerrar();
}

size_t armar_fin(char *buf, const char *tipo, uint32_t n, uint32_t ms) {
  Escritor e(buf);
  e.campo("t"), e.cadena("fin");
  e.campo("tipo"), e.cadena(tipo);
  e.campo("n"), e.entero(n);
  e.campo("ms"), e.entero(ms);
  return e.cerrar();
}

size_t armar_estado(char *buf, const char *escaneo, int canal, uint32_t uptime_s, int vbat_mv) {
  Escritor e(buf);
  e.campo("t"), e.cadena("estado");
  e.campo("escaneo"), e.cadena(escaneo);
  e.campo("canal"), e.entero(canal);
  e.campo("uptime"), e.entero(uptime_s);
  e.campo("vbat_mv");
  if (vbat_mv < 0)
    e.txt("null");
  else
    e.entero(vbat_mv);
  return e.cerrar();
}

size_t armar_ok(char *buf, const char *c) {
  Escritor e(buf);
  e.campo("t"), e.cadena("ok");
  e.campo("c"), e.cadena(c);
  return e.cerrar();
}

size_t armar_error(char *buf, const char *cod, const char *msg) {
  Escritor e(buf);
  e.campo("t"), e.cadena("error");
  e.campo("cod"), e.cadena(cod);
  e.campo("msg"), e.cadena(msg);
  return e.cerrar();
}

Resultado parsear_orden(const char *linea, size_t len) {
  Resultado r;
  Lector L{linea, linea + len};
  auto malo = [&r](Fallo f, const char *m) {
    r.orden = Orden::ninguna;
    r.fallo = f;
    r.msg = m;
    return r;
  };

  L.ws();
  if (L.p == L.fin) return r;  // línea en blanco: se ignora sin error

  char c[16] = "", que[16] = "";
  bool c_cad = false, que_cad = false, hay_n = false, n_entero = false;
  long n = 0;
  if (!L.ve('{')) return malo(Fallo::json_invalido, "no es un objeto JSON");
  if (!L.ve('}')) {
    do {
      L.ws();
      char clave[16];
      if (!L.cadena(clave, sizeof clave) || !L.ve(':')) return malo(Fallo::json_invalido, "clave invalida");
      L.ws();
      bool es_c = strcmp(clave, "c") == 0, es_que = strcmp(clave, "que") == 0;
      if (es_c || es_que) {
        bool &es_cad = es_c ? c_cad : que_cad;
        es_cad = L.p < L.fin && *L.p == '"';
        if (es_cad ? !L.cadena(es_c ? c : que, 16) : !L.valor(0))
          return malo(Fallo::json_invalido, "valor invalido");
      } else if (strcmp(clave, "n") == 0) {
        hay_n = true;
        bool es_num = L.p < L.fin && (*L.p == '-' || Lector::digito(*L.p));
        n_entero = false;
        if (es_num ? !L.numero(&n_entero, &n) : !L.valor(0))
          return malo(Fallo::json_invalido, "valor invalido");
      } else if (!L.valor(0)) {
        return malo(Fallo::json_invalido, "valor invalido");
      }
    } while (L.ve(','));
    if (!L.ve('}')) return malo(Fallo::json_invalido, "falta '}'");
  }
  L.ws();
  if (L.p != L.fin) return malo(Fallo::json_invalido, "sobra texto despues del objeto");

  if (!c_cad) return malo(Fallo::orden_invalida, "falta 'c' o no es cadena");
  if (strcmp(c, "hola") == 0) {
    r.orden = Orden::hola;
  } else if (strcmp(c, "parar") == 0) {
    r.orden = Orden::parar;
  } else if (strcmp(c, "estado") == 0) {
    r.orden = Orden::estado;
  } else if (strcmp(c, "escanear") == 0) {
    if (que_cad && strcmp(que, "wifi") == 0)
      r.que = Que::wifi;
    else if (que_cad && strcmp(que, "ble") == 0)
      r.que = Que::ble;
    else if (que_cad && strcmp(que, "ambos") == 0)
      r.que = Que::ambos;
    else
      return malo(Fallo::orden_invalida, "'que' debe ser wifi, ble o ambos");
    r.orden = Orden::escanear;
  } else if (strcmp(c, "canal") == 0) {
    if (!hay_n || !n_entero) return malo(Fallo::orden_invalida, "'n' debe ser entero");
    if (n < 0 || n > 14) return malo(Fallo::fuera_de_rango, "'n' va de 0 a 14");
    r.orden = Orden::canal;
    r.n = static_cast<int>(n);
  } else {
    return malo(Fallo::orden_invalida, "orden desconocida");
  }
  return r;
}

const char *nombre_fallo(Fallo f) {
  switch (f) {
    case Fallo::orden_invalida: return "orden_invalida";
    case Fallo::json_invalido: return "json_invalido";
    case Fallo::fuera_de_rango: return "fuera_de_rango";
    default: return "interno";
  }
}

const char *nombre_orden(Orden o) {
  switch (o) {
    case Orden::hola: return "hola";
    case Orden::escanear: return "escanear";
    case Orden::parar: return "parar";
    case Orden::canal: return "canal";
    case Orden::estado: return "estado";
    default: return "";
  }
}

LectorLineas::Evento LectorLineas::agregar(char c) {
  if (lista_) n_ = 0, lista_ = false;  // la línea anterior ya se leyó
  if (c == '\n') {
    if (descartando_) {
      descartando_ = false;
      n_ = 0;
      return nada;  // ya se avisó cuando se pasó del largo
    }
    buf_[n_] = '\0';
    lista_ = true;
    return linea;
  }
  if (descartando_) return nada;
  if (n_ >= MAX_LINEA) {
    descartando_ = true;
    n_ = 0;
    return linea_larga;
  }
  buf_[n_++] = c;
  return nada;
}

LimitadorMac::Entrada *LimitadorMac::lugar(const char *mac, uint32_t ahora_ms) {
  Entrada *destino = nullptr;
  for (Entrada &e : tabla_)
    if (e.usada && strncasecmp(e.mac, mac, 17) == 0) return ahora_ms - e.ultimo < 1000 ? nullptr : &e;
  for (Entrada &e : tabla_) {
    if (!e.usada) return &e;
    if (!destino || ahora_ms - e.ultimo > ahora_ms - destino->ultimo) destino = &e;
  }
  // Tabla llena: solo se olvida una MAC que ya cumplió su segundo; si no, la
  // nueva espera, para no romper el límite de las que están.
  return ahora_ms - destino->ultimo < 1000 ? nullptr : destino;
}

void LimitadorMac::anotar(const char *mac, uint32_t ahora_ms) {
  Entrada *e = lugar(mac, ahora_ms);
  if (!e) return;
  snprintf(e->mac, sizeof e->mac, "%s", mac);
  e->ultimo = ahora_ms;
  e->usada = true;
}

bool LimitadorMac::permitir(const char *mac, uint32_t ahora_ms) {
  if (!listo(mac, ahora_ms)) return false;
  anotar(mac, ahora_ms);
  return true;
}

}  // namespace proto
