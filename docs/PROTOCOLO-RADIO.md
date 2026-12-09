# Protocolo `deck-radio` (v1)

Contrato entre el firmware de la ESP32 (`firmware/deck-radio/`) y quien lo lea: la app Radar del deck o cualquier programa. La versión de este documento es la que va en el campo `v`.

## Transporte
- USB-CDC. En la ESP32-C6 es el USB Serial/JTAG nativo, VID:PID `303a:1001`, y en Linux aparece como `/dev/ttyACM*`. El host lo abre por `/dev/serial/by-id/usb-Espressif*`.
- Por ser USB-CDC, la velocidad se ignora; el host configura 115200 8N1 por compatibilidad.
- Cada mensaje es **una línea UTF-8 con un objeto JSON** que termina en `\n`, y no puede pasar de **512 bytes** (sin contar el `\n`). Las líneas más largas no se emiten.
- Las cadenas escapan `"`, `\` y los caracteres de control (`\u00XX`). Un SSID que no sea UTF-8 válido se manda en hexadecimal, en el campo `ssid_hex`, con `ssid` vacío.

## Mensajes de la ESP32 al host (campo `t`)

| `t` | Campos | Cuándo |
|---|---|---|
| `hola` | `v` (int, 1), `fw` (string), `chip` (string), `caps` (lista: `"wifi"`, `"ble"`) | Al arrancar y como respuesta a `{"c":"hola"}` |
| `wifi` | `bssid` (`"aa:bb:cc:dd:ee:ff"`), `ssid` (string; vacío si está oculto), `ch` (1–14), `rssi` (int negativo, dBm), `auth` (`open`, `wep`, `wpa`, `wpa2`, `wpa3`, `wpa2-ent` u `otro`), `ts` (ms desde el arranque) | Una línea por red en cada barrido |
| `ble` | `mac` (`"aa:bb:cc:dd:ee:ff"`), `name` (string; vacío si no hay), `rssi` (int negativo, dBm), `ts` | Por dispositivo, **a lo más una vez por segundo** por `mac` |
| `fin` | `tipo` (`wifi` o `ble`), `n` (cuántos se reportaron), `ms` (duración) | Al terminar un barrido |
| `estado` | `escaneo` (`wifi`, `ble`, `ambos` o `parado`), `canal` (0 = todos), `uptime` (s), `vbat_mv` (int o `null`) | Cada 5 s y como respuesta a `{"c":"estado"}` |
| `ok` | `c` (la orden aceptada) | Después de cada orden válida |
| `error` | `cod` (`orden_invalida`, `json_invalido`, `fuera_de_rango` o `interno`), `msg` (string) | Ante una orden mala o un fallo |

`bssid` y `mac` van siempre en minúsculas. `rssi` es siempre un entero negativo: un 0 o un valor positivo no se emite.

`vbat_mv` es la tensión de la batería del deck, leída con un divisor en un ADC. En la v1 vale `null` mientras no haya divisor conectado: nunca se inventa un valor.

## Órdenes del host a la ESP32 (campo `c`)

| Orden | Efecto |
|---|---|
| `{"c":"hola"}` | Responde `hola` |
| `{"c":"escanear","que":"wifi"\|"ble"\|"ambos"}` | Inicia barridos continuos |
| `{"c":"parar"}` | Detiene los barridos |
| `{"c":"canal","n":0..14}` | 0 recorre todos los canales; si no, se queda en el canal `n` (solo Wi-Fi) |
| `{"c":"estado"}` | Responde `estado` |

Al arrancar, el firmware queda en `escaneo: "ambos"` y `canal: 0`, y emite `hola`.

**El firmware v1 solo recibe: no transmite tramas de ataque.** Una orden que transmita (en una versión futura) va a tener un campo de confirmación, y el host la pide a la persona antes de mandarla.

## Reglas para el host
- Ignorar sin caerse las líneas que no son JSON, los `t` desconocidos y los campos de más. Contarlos y mostrarlos como «líneas descartadas».
- Si pasan más de 10 s sin ninguna línea, mostrar la radio como «sin respuesta». Si el puerto desaparece, mostrarla como «desconectada» y reintentar cada 2 s.
- Al abrir el puerto, mandar `{"c":"hola"}` y esperar la respuesta; no depender del `hola` del arranque.
- Si `hola.v` es distinto de 1: mostrar «versión de protocolo no soportada» y no interpretar el resto.

## Ejemplos
```
{"t":"hola","v":1,"fw":"deck-radio 0.1.0","chip":"esp32c6","caps":["wifi","ble"]}
{"t":"wifi","bssid":"12:34:56:78:9a:bc","ssid":"casa","ch":6,"rssi":-48,"auth":"wpa2","ts":15230}
{"t":"fin","tipo":"wifi","n":1,"ms":2950}
{"t":"ble","mac":"c0:ff:ee:00:11:22","name":"","rssi":-77,"ts":15710}
{"t":"estado","escaneo":"ambos","canal":0,"uptime":20,"vbat_mv":null}
{"c":"canal","n":11}
{"t":"ok","c":"canal"}
```
