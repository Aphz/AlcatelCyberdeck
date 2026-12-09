"""Pruebas del validador deck-radio v1 y de los datos de prueba de fixtures/radio/.

Se corren desde la raíz del repo:
    python3 -I -m unittest discover -s tools -p 'test_*.py'
"""
import json
import subprocess
import sys
import unittest
from pathlib import Path

import validar_radio as vr

RAIZ = Path(__file__).resolve().parent.parent
FIXTURES = RAIZ / "fixtures" / "radio"
FALTA = object()  # marca para quitar un campo (None es un valor válido: vbat_mv null)

# Una línea válida de cada tipo, tomadas del protocolo.
BASE = {
    "hola": {"t": "hola", "v": 1, "fw": "deck-radio 0.1.0", "chip": "esp32c6", "caps": ["wifi", "ble"]},
    "wifi": {"t": "wifi", "bssid": "02:00:00:00:00:01", "ssid": "casa", "ch": 6, "rssi": -48,
             "auth": "wpa2", "ts": 15230},
    "ble": {"t": "ble", "mac": "02:00:00:00:01:01", "name": "", "rssi": -77, "ts": 15710},
    "fin": {"t": "fin", "tipo": "wifi", "n": 1, "ms": 2950},
    "estado": {"t": "estado", "escaneo": "ambos", "canal": 0, "uptime": 20, "vbat_mv": None},
    "ok": {"t": "ok", "c": "canal"},
    "error": {"t": "error", "cod": "orden_invalida", "msg": "orden desconocida"},
}


def linea(t, **cambios):
    """La línea base de tipo `t` con los campos cambiados (FALTA = quitar el campo)."""
    o = dict(BASE[t])
    for campo, valor in cambios.items():
        if valor is FALTA:
            del o[campo]
        else:
            o[campo] = valor
    return json.dumps(o, ensure_ascii=False, separators=(",", ":"))


def linea_de_bytes(n):
    """Una línea wifi válida de exactamente n bytes, con ñ (2 bytes) para que bytes != caracteres."""
    pad = n - len(linea("wifi", ssid="").encode())
    s = linea("wifi", ssid="ñ" * (pad // 2) + "x" * (pad % 2))
    assert len(s.encode()) == n and len(s) < n
    return s


BUENAS = [linea(t) for t in BASE] + [
    linea("hola", caps=[]),
    linea("wifi", ssid=""),                                    # red oculta
    linea("wifi", ssid='Casa "Los Pinos"'),                    # comillas escapadas
    linea("wifi", ssid="Cafetería Ñandú"),
    linea("wifi", ssid="", ssid_hex="c3"),                     # SSID que no es UTF-8
    linea("wifi", ch=1), linea("wifi", ch=14), linea("wifi", rssi=-1),
    *[linea("wifi", auth=a) for a in ("open", "wep", "wpa", "wpa2", "wpa3", "wpa2-ent", "otro")],
    linea("ble", name="Pulsera"),
    linea("fin", tipo="ble"),
    *[linea("estado", escaneo=e) for e in ("wifi", "ble", "ambos", "parado")],
    linea("estado", canal=14, vbat_mv=3900),
    *[linea("error", cod=c) for c in ("orden_invalida", "json_invalido", "fuera_de_rango", "interno")],
    linea("wifi", extra="ignorado"),                           # campos de más se ignoran
    linea("wifi") + "\r\n",
    linea_de_bytes(512),                                       # justo en el límite
]

# (línea, trozo que debe aparecer en el motivo)
MALAS = [
    ("", "no es JSON"),
    ("hola", "no es JSON"),
    ('{"t":"wifi","bssid":"02:00:00', "no es JSON"),            # cortada a la mitad
    ("[1,2]", "no es un objeto"),
    ('{"v":1}', "falta campo 't'"),
    ('{"t":"gps"}', "t desconocido"),
    ('{"t":7}', "t desconocido"),
    ('{"t":"batería"}', "t desconocido"),                      # el motivo sale en ASCII
    (linea("hola", v=2), "version no soportada"),
    (linea("hola", v=0), "version no soportada"),
    (linea("hola", v=True), "campo 'v'"),
    (linea("hola", v="1"), "campo 'v'"),
    (linea("hola", v=1.0), "campo 'v'"),
    (linea("hola", v=FALTA), "falta campo 'v'"),
    (linea("hola", fw=3), "campo 'fw'"),
    (linea("hola", chip=FALTA), "falta campo 'chip'"),
    (linea("hola", caps=["wifi", "lora"]), "campo 'caps'"),
    (linea("hola", caps="wifi"), "campo 'caps'"),
    (linea("wifi", bssid="AA:BB:CC:DD:EE:FF"), "campo 'bssid'"),
    (linea("wifi", bssid="02:00:00:00:00"), "campo 'bssid'"),
    (linea("wifi", bssid="02-00-00-00-00-01"), "campo 'bssid'"),
    (linea("wifi", bssid="02:00:00:00:00:01\n"), "campo 'bssid'"),
    (linea("wifi", bssid=FALTA), "falta campo 'bssid'"),
    (linea("wifi", ssid=5), "campo 'ssid'"),
    (linea("wifi", ssid=FALTA), "falta campo 'ssid'"),
    (linea("wifi", ch=0), "campo 'ch'"),
    (linea("wifi", ch=15), "campo 'ch'"),
    (linea("wifi", ch="6"), "campo 'ch'"),
    (linea("wifi", ch=True), "campo 'ch'"),
    (linea("wifi", ch=6.0), "campo 'ch'"),
    (linea("wifi", rssi=0), "campo 'rssi'"),
    (linea("wifi", rssi=5), "campo 'rssi'"),
    (linea("wifi", rssi=-48.5), "campo 'rssi'"),
    (linea("wifi", rssi="-48"), "campo 'rssi'"),
    (linea("wifi", auth="wpa4"), "campo 'auth'"),
    (linea("wifi", auth="WPA2"), "campo 'auth'"),
    (linea("wifi", ts=-1), "campo 'ts'"),
    (linea("wifi", ts=FALTA), "falta campo 'ts'"),
    (linea("wifi", ssid="", ssid_hex="zz"), "campo 'ssid_hex'"),
    (linea("wifi", ssid="", ssid_hex="abc"), "campo 'ssid_hex'"),
    (linea("wifi", ssid="x", ssid_hex="c3"), "campo 'ssid_hex'"),
    (linea("ble", mac="c0:ff:ee"), "campo 'mac'"),
    (linea("ble", mac="C0:FF:EE:00:11:22"), "campo 'mac'"),
    (linea("ble", name=FALTA), "falta campo 'name'"),
    (linea("ble", rssi=0), "campo 'rssi'"),
    (linea("ble", ts="x"), "campo 'ts'"),
    (linea("fin", tipo="bt"), "campo 'tipo'"),
    (linea("fin", n=-1), "campo 'n'"),
    (linea("fin", ms=FALTA), "falta campo 'ms'"),
    (linea("estado", escaneo="todo"), "campo 'escaneo'"),
    (linea("estado", canal=15), "campo 'canal'"),
    (linea("estado", canal=-1), "campo 'canal'"),
    (linea("estado", uptime=-5), "campo 'uptime'"),
    (linea("estado", vbat_mv="3900"), "campo 'vbat_mv'"),
    (linea("estado", vbat_mv=FALTA), "falta campo 'vbat_mv'"),
    (linea("ok", c=FALTA), "falta campo 'c'"),
    (linea("ok", c=3), "campo 'c'"),
    (linea("error", cod="otro"), "campo 'cod'"),
    (linea("error", msg=FALTA), "falta campo 'msg'"),
    (linea_de_bytes(513), "mas de 512 bytes"),                 # 513 bytes, pero menos caracteres
    ("x" * 600, "mas de 512 bytes"),
]


class Validar(unittest.TestCase):
    def test_buenas(self):
        for texto in BUENAS:
            with self.subTest(texto=texto[:80]):
                self.assertEqual(vr.validar_linea(texto), (True, "ok"))

    def test_malas(self):
        for texto, motivo in MALAS:
            with self.subTest(texto=texto[:80]):
                ok, m = vr.validar_linea(texto)
                self.assertFalse(ok)
                self.assertIn(motivo, m)
                self.assertTrue(m.isascii())

    def test_bytes(self):
        self.assertEqual(vr.validar_linea(linea("fin").encode() + b"\n"), (True, "ok"))
        self.assertEqual(vr.validar_linea(b'{"t":"fin"\xff}'), (False, "no es UTF-8"))

    def test_resumen(self):
        r = vr.resumen([linea("hola"), linea("wifi"), linea("wifi", ssid="otra"),
                        linea("ble"), "basura", linea("wifi", ch=0)])
        self.assertEqual(r["total"], 6)
        self.assertEqual(r["por_t"], {"hola": 1, "wifi": 2, "ble": 1})
        self.assertEqual(r["hola_v"], 1)
        self.assertEqual(r["redes_wifi"], {"02:00:00:00:00:01"})  # misma bssid dos veces
        self.assertEqual(r["dispositivos_ble"], {"02:00:00:00:01:01"})
        self.assertEqual([n for n, _ in r["descartadas"]], [5, 6])


def cargar(nombre):
    return (FIXTURES / nombre).read_bytes().split(b"\n")[:-1]  # como los lee el CLI


class SesionNormal(unittest.TestCase):
    def setUp(self):
        self.lineas = cargar("sesion-normal.jsonl")
        self.objs = [json.loads(x) for x in self.lineas]  # todas deben ser JSON

    def test_resumen(self):
        r = vr.resumen(self.lineas)
        self.assertEqual(r["descartadas"], [])
        self.assertEqual(r["por_t"], {"hola": 1, "wifi": 120, "ble": 30, "fin": 6, "estado": 3})
        self.assertEqual(r["hola_v"], 1)
        self.assertEqual(len(r["redes_wifi"]), 40)
        self.assertEqual(len(r["dispositivos_ble"]), 30)

    def test_ssid_especiales(self):
        ssids = {o["ssid"] for o in self.objs if o["t"] == "wifi"}
        self.assertIn("", ssids)
        self.assertTrue(any(not s.isascii() for s in ssids))
        self.assertTrue(any('"' in s for s in ssids))
        self.assertIn(b'\\"', cargar("sesion-normal.jsonl")[5])  # la comilla va escapada en el archivo

    def test_barridos(self):
        # cada fin de wifi cierra un barrido con 40 líneas
        n = 0
        for o in self.objs:
            n += o["t"] == "wifi"
            if o["t"] == "fin" and o["tipo"] == "wifi":
                self.assertEqual((o["n"], n), (40, 40))
                n = 0
        self.assertEqual({o["ch"] for o in self.objs if o["t"] == "wifi"} & {1, 14}, {1, 14})
        self.assertEqual({o["auth"] for o in self.objs if o["t"] == "wifi"},
                         {"open", "wep", "wpa", "wpa2", "wpa3", "wpa2-ent", "otro"})

    def test_orden_y_tiempos(self):
        self.assertEqual(self.objs[0]["t"], "hola")
        ts = [o["ts"] for o in self.objs if "ts" in o]
        self.assertEqual(ts, sorted(ts))
        self.assertEqual([o["uptime"] for o in self.objs if o["t"] == "estado"], [5, 10, 15])


class SesionRuido(unittest.TestCase):
    ESPERADAS = [(1, "no es JSON valido"), (2, "version no soportada"), (5, "campo 'ch'"),
                 (6, "no es JSON valido"), (8, "t desconocido"), (10, "no es JSON valido"),
                 (11, "mas de 512 bytes")]

    def test_exactamente_las_invalidas(self):
        lineas = cargar("sesion-ruido.jsonl")
        r = vr.resumen(lineas)
        self.assertEqual([n for n, _ in r["descartadas"]], [n for n, _ in self.ESPERADAS])
        for (n, motivo), (_, esperado) in zip(r["descartadas"], self.ESPERADAS):
            self.assertIn(esperado, motivo, "linea %d" % n)
        self.assertEqual(len(lineas[10]), 600)
        self.assertEqual(r["hola_v"], 2)
        self.assertEqual(r["total"] - len(r["descartadas"]), 7)


class Cli(unittest.TestCase):
    def correr(self, *args):
        return subprocess.run([sys.executable, "-I", str(RAIZ / "tools" / "validar_radio.py"), *args],
                              capture_output=True, text=True)

    def test_codigos_de_salida(self):
        self.assertEqual(self.correr(str(FIXTURES / "sesion-normal.jsonl")).returncode, 0)
        r = self.correr(str(FIXTURES / "sesion-ruido.jsonl"))
        self.assertEqual(r.returncode, 1)
        self.assertIn("Lineas descartadas: 7", r.stdout)
        self.assertEqual(self.correr(str(FIXTURES / "no-existe.jsonl")).returncode, 2)
        self.assertEqual(self.correr().returncode, 2)


if __name__ == "__main__":
    unittest.main()
