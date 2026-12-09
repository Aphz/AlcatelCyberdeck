#!/usr/bin/env python3
"""Validador del protocolo deck-radio v1 (docs/PROTOCOLO-RADIO.md).

Revisa las líneas que la ESP32 manda al host (campo `t`). Las órdenes del host
(campo `c`) no se validan aquí. Solo usa la biblioteca estándar.

Uso: python3 -I tools/validar_radio.py ARCHIVO.jsonl
Sale con 0 si todas las líneas son válidas, con 1 si hay alguna inválida y
con 2 si no se pudo leer el archivo.

La salida por consola y los motivos son ASCII a propósito: así no dependen de
la codificación del terminal.
"""
import json
import re
import sys
from collections import Counter

MAX_BYTES = 512  # largo máximo de una línea, sin contar el salto de línea final

# MAC y BSSID van en minúsculas, como los emite el firmware; con mayúsculas el
# host contaría dos veces el mismo dispositivo.
_MAC = re.compile(r"[0-9a-f]{2}(:[0-9a-f]{2}){5}")
_HEX = re.compile(r"([0-9a-fA-F]{2})+")


def _cadena(v):
    return None if isinstance(v, str) else "no es cadena"


def _entero(minimo=None, maximo=None, o_nulo=False):
    def revisar(v):
        if v is None and o_nulo:
            return None
        if isinstance(v, bool) or not isinstance(v, int):  # bool es subclase de int
            return "no es entero"
        if (minimo is not None and v < minimo) or (maximo is not None and v > maximo):
            return "fuera de rango %s..%s" % (
                "" if minimo is None else minimo, "" if maximo is None else maximo)
        return None
    return revisar


def _uno_de(*opciones):
    return lambda v: None if isinstance(v, str) and v in opciones else "valor no permitido"


def _mac(v):
    return None if isinstance(v, str) and _MAC.fullmatch(v) else "formato invalido (aa:bb:cc:dd:ee:ff)"


def _caps(v):
    ok = isinstance(v, list) and all(isinstance(c, str) and c in ("wifi", "ble") for c in v)
    return None if ok else "debe ser lista con 'wifi' y/o 'ble'"


_RSSI = _entero(maximo=-1)  # dBm: siempre negativo, 0 no vale
_ESPEC = {
    "hola": {"v": _entero(), "fw": _cadena, "chip": _cadena, "caps": _caps},
    "wifi": {"bssid": _mac, "ssid": _cadena, "ch": _entero(1, 14), "rssi": _RSSI,
             "auth": _uno_de("open", "wep", "wpa", "wpa2", "wpa3", "wpa2-ent", "otro"),
             "ts": _entero(0)},
    "ble": {"mac": _mac, "name": _cadena, "rssi": _RSSI, "ts": _entero(0)},
    "fin": {"tipo": _uno_de("wifi", "ble"), "n": _entero(0), "ms": _entero(0)},
    "estado": {"escaneo": _uno_de("wifi", "ble", "ambos", "parado"), "canal": _entero(0, 14),
               "uptime": _entero(0), "vbat_mv": _entero(0, o_nulo=True)},
    "ok": {"c": _cadena},
    "error": {"cod": _uno_de("orden_invalida", "json_invalido", "fuera_de_rango", "interno"),
              "msg": _cadena},
}


def _analizar(texto):
    """Devuelve (objeto, motivo). El motivo es None si la línea es válida."""
    if isinstance(texto, bytes):
        try:
            texto = texto.decode("utf-8")
        except UnicodeDecodeError:
            return None, "no es UTF-8"
    texto = texto.rstrip("\r\n")
    if len(texto.encode("utf-8")) > MAX_BYTES:
        return None, "mas de %d bytes" % MAX_BYTES
    try:
        obj = json.loads(texto)
    except ValueError:
        return None, "no es JSON valido"
    if not isinstance(obj, dict):
        return None, "no es un objeto JSON"
    t = obj.get("t")
    if "t" not in obj:
        return obj, "falta campo 't'"
    if not isinstance(t, str) or t not in _ESPEC:
        return obj, "t desconocido: %a" % (t,)
    v = obj.get("v")
    if t == "hola" and type(v) is int and v != 1:  # type() is: excluye bool
        return obj, "version no soportada"
    for campo, revisar in _ESPEC[t].items():
        if campo not in obj:
            return obj, "falta campo '%s'" % campo
        problema = revisar(obj[campo])
        if problema:
            return obj, "campo '%s': %s" % (campo, problema)
    # SSID que no es UTF-8: va en hexadecimal y `ssid` queda vacío.
    if t == "wifi" and "ssid_hex" in obj:
        h = obj["ssid_hex"]
        if not (isinstance(h, str) and _HEX.fullmatch(h) and obj["ssid"] == ""):
            return obj, "campo 'ssid_hex': hexadecimal de largo par, con ssid vacio"
    return obj, None


def validar_linea(texto):
    """Aplica el protocolo v1 a una línea (str o bytes). Devuelve (ok, motivo)."""
    motivo = _analizar(texto)[1]
    return motivo is None, motivo or "ok"


def resumen(lineas):
    """Resume una sesión. `descartadas` es una lista de (n° de línea desde 1, motivo)."""
    por_t, descartadas, wifi, ble, hola_v, n = Counter(), [], set(), set(), None, 0
    for n, linea in enumerate(lineas, 1):
        obj, motivo = _analizar(linea)
        if obj and obj.get("t") == "hola" and type(obj.get("v")) is int:
            hola_v = obj["v"]  # también si no se soporta, para poder mostrarla
        if motivo:
            descartadas.append((n, motivo))
            continue
        por_t[obj["t"]] += 1
        if obj["t"] == "wifi":
            wifi.add(obj["bssid"])
        elif obj["t"] == "ble":
            ble.add(obj["mac"])
    return {"total": n, "por_t": dict(por_t), "descartadas": descartadas, "hola_v": hola_v,
            "redes_wifi": wifi, "dispositivos_ble": ble}


def main(argv):
    if len(argv) != 2:
        print("uso: python3 -I tools/validar_radio.py ARCHIVO.jsonl", file=sys.stderr)
        return 2
    try:
        with open(argv[1], "rb") as f:  # binario: el ruido puede traer bytes no UTF-8
            r = resumen(f)
    except OSError as e:
        print("no se pudo leer %s: %s" % (argv[1], e.strerror), file=sys.stderr)
        return 2
    print("Lineas: %d" % r["total"])
    print("Por tipo: " + " ".join("%s=%d" % kv for kv in sorted(r["por_t"].items())))
    print("Version de hola: %s" % ("ninguna" if r["hola_v"] is None else r["hola_v"]))
    print("Redes Wi-Fi unicas (bssid): %d" % len(r["redes_wifi"]))
    print("Dispositivos BLE unicos (mac): %d" % len(r["dispositivos_ble"]))
    print("Lineas descartadas: %d" % len(r["descartadas"]))
    for n, motivo in r["descartadas"]:
        print("  linea %d: %s" % (n, motivo))
    return 1 if r["descartadas"] else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
