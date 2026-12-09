# Protocolo `deck-radio` (v1)

Contrato entre el firmware de la ESP32 (`firmware/deck-radio/`) y quien lo lea: la app Radar del deck o cualquier programa. La versión de este documento es la que va en el campo `v`.

## Transporte
Hay dos transportes y llevan exactamente lo mismo: las mismas líneas y las mismas órdenes. La ESP32 entrega **cada línea por todos los transportes que tengan un host** (el puerto USB abierto y/o un central BLE suscrito) y atiende las órdenes que lleguen por cualquiera de los dos. Una respuesta sale por los dos, no solo por el que mandó la orden.

- **USB-CDC** (desarrollo). En la ESP32-C6 es el USB Serial/JTAG nativo, VID:PID `303a:1001`, y en Linux aparece como `/dev/ttyACM*`. El host lo abre por `/dev/serial/by-id/usb-Espressif*`.
- **BLE GATT** (deck final, la tablet tiene un solo puerto USB). Ver [Transporte BLE](#transporte-ble-gatt).
- Por ser USB-CDC, la velocidad se ignora; el host configura 115200 8N1 por compatibilidad.
- Cada mensaje es **una línea UTF-8 con un objeto JSON** que termina en `\n`, y no puede pasar de **512 bytes** (sin contar el `\n`). Las líneas más largas no se emiten. Esto vale igual por BLE.
- Las cadenas escapan `"`, `\` y los caracteres de control (`\u00XX`). Un SSID que no sea UTF-8 válido se manda en hexadecimal, en el campo `ssid_hex`, con `ssid` vacío.

### Transporte BLE (GATT)
La C6 es el periférico (servidor GATT) y la tablet es el central. **Estado: compila y la fragmentación tiene pruebas en el PC, pero el emparejamiento, el MTU real y la coexistencia con el escaneo todavía no se han probado en la placa.**

**Anuncio.** Nombre `deck-radio`, conectable. El paquete de anuncio lleva los flags y el UUID del servicio (21 de 31 bytes); el nombre no cabe ahí y va en la respuesta al escaneo, así que para ver el nombre el host tiene que escanear en modo activo (el de BlueZ lo es). Intervalo de 100 a 150 ms. La C6 anuncia solo mientras no hay una conexión, y revisa cada 500 ms que siga anunciando.

**Servicio.** UUID de 128 bits propios, generados al azar para este proyecto:

| Qué | UUID | Propiedades | Permiso |
|---|---|---|---|
| Servicio `deck-radio` | `cb1d6174-6fdd-4bfe-ada2-b4e54dcbab59` | | |
| Órdenes (el host escribe) | `6c01e66c-392f-48e5-9db5-2d5089bed7f1` | write, write without response | enlace cifrado |
| Datos (la C6 notifica) | `4a4f001d-cdce-4ef4-ad50-bd13096b4b8c` | notify | enlace cifrado para activar las notificaciones (CCCD) |

**MTU y fragmentación.** La C6 pide un MTU ATT de **247** (una PDU de enlace de 251 bytes menos los 4 de L2CAP) y el host lo negocia al conectar (BlueZ lo hace solo). Cada notificación lleva a lo más `MTU − 3` bytes: 244 con el MTU de 247, 20 si no se negoció (MTU 23). El firmware lee el MTU de la conexión en cada envío.
- Las notificaciones son trozos de un **flujo de bytes** y no coinciden con las líneas: una notificación puede traer el final de una línea y el principio de la siguiente. El host junta los bytes y corta en cada `\n`.
- Las órdenes igual, al revés: el host puede partir una orden en varias escrituras (cada una de a lo más `MTU − 3` bytes) o mandar varias órdenes en una. La C6 junta hasta el `\n` (máximo 512 bytes, como por USB) con un lector propio del BLE, distinto del USB, que se reinicia en cada conexión. Si se pierde una escritura, la orden queda incompleta y la C6 la rechaza con `error` (`json_invalido`).
- **Línea entera o nada.** Las líneas entran enteras a una cola de salida de 8 KB; si una no cabe, se bota entera (nunca media). Si una notificación no sale porque el host del BLE no tiene buffers, la C6 reintenta el mismo trozo 100 ms después, sin saltarse ninguno. Al desconectar se bota lo que quedaba, y la conexión siguiente parte en el borde de una línea.
- **Ritmo.** A lo más 3 notificaciones cada 30 ms, para no llenar los buffers del stack. Con MTU 244 son unos 24 KB/s, de sobra; **sin negociar el MTU bajan a unos 2 KB/s** y un barrido Wi-Fi seguido de BLE puede botar líneas. El host debe negociar el MTU.

**Seguridad.** Hay que emparejar con vinculación (bonding) antes de hablar con la C6: escribir órdenes y suscribirse a los datos exigen enlace cifrado, y sin él ATT responde «cifrado insuficiente». Además el firmware corta la conexión si el emparejamiento falla o si el central no se vincula. Usa Secure Connections (el stack también acepta el emparejamiento legacy si el central no lo soporta) con **Just Works**, porque el deck no tiene pantalla ni teclado para comparar un código. Los vínculos quedan en la partición NVS de la flash y sobreviven a los reinicios. Riesgos de la v1:
- Just Works no autentica a nadie ni protege contra un intermediario (MITM). La C6 se empareja con cualquiera que esté a su alcance mientras anuncia, y no hay botón ni ventana de emparejamiento. Quien lo logre lee todos los barridos (qué redes y dispositivos hay cerca) y puede mandar órdenes (empezar, parar, canal). No puede hacerle transmitir tramas de ataque: el firmware no sabe hacerlo.
- Conviene emparejar una sola vez, en un lugar controlado. En la v1 no hay cómo listar los vínculos que guarda la C6: si hay dudas de quién más se emparejó, hay que borrarlos todos y emparejar la tablet de nuevo.
- El stack guarda hasta 3 vínculos. Con el cuarto pisa el más viejo, que podría ser el de la tablet; hay que volver a emparejarla.
- Si un central ya vinculado vuelve a pedir emparejamiento (la tablet olvidó el vínculo, o alguien imita su dirección), la librería borra el vínculo viejo y acepta el nuevo, sin preguntar.
- Una sola conexión a la vez, y la toma el primero que llegue: otro central puede ocupar la conexión, aun sin emparejar, y la tablet no podrá conectarse hasta que se suelte. No hay límite de tiempo en la v1.
- Para olvidar todos los vínculos hay que borrar la NVS con el USB de la C6 conectado a un computador (`esptool --chip esp32c6 erase_region 0x9000 0x5000`; es una escritura en la flash, así que la hace el dueño del equipo). La tablet también tiene que olvidar el suyo.

**Coexistencia con el escaneo.** En la C6 el Wi-Fi y el BLE comparten radio. Qué se eligió para que el escaneo no corte la conexión:

| Qué | Valor | Por qué |
|---|---|---|
| Parámetros de conexión que pide la C6 | intervalo 30–50 ms, latencia 0, timeout de supervisión **6 s** | El timeout es mayor que un barrido Wi-Fi completo (unos 14 canales × 120 ms, cerca de 2 s): aunque el Wi-Fi acapare la radio todo un barrido, el enlace no se da por perdido. La latencia 0 deja responder las órdenes rápido. La C6 los pide 1,5 s después de que se conecta, sin esperar al emparejamiento. Hasta que el central los acepte rige el timeout que él eligió al conectar, y el **central tiene la última palabra**: la tablet debería abrir la conexión con un timeout holgado (4 a 6 s), aceptar la actualización y no pedir un timeout menor. |
| Barrido BLE (pasivo) sin conexión | ventana 90 ms de cada 100 ms | Lo más cerca de escucha continua. |
| Barrido BLE con un central conectado | ventana 40 ms de cada 160 ms (25 %) | Deja libre la radio para los eventos de conexión y para el Wi-Fi. Se ven menos anuncios por barrido (los que anuncian cada 100 ms o menos deberían seguir apareciendo en un barrido de 5 s, sin medirlo todavía). Vale desde el barrido siguiente. |
| Pausa entre barridos Wi-Fi con un central conectado | 250 ms | En modo `wifi` los barridos eran seguidos; con la pausa la radio queda libre al menos 250 ms cada ~2 s. En `ambos` ya hay 5 s de BLE entre uno y otro. |
| Barrido Wi-Fi | sin cambios: activo, 120 ms por canal | Más corto perdería redes que responden lento. |

Los números son una primera elección razonada, no medida: si en la placa se ve que la conexión se cae durante un barrido, lo primero que se toca es la pausa entre barridos y la ventana de escaneo.

**Para el host por BLE.**
1. Escanear por el UUID del servicio (o por el nombre `deck-radio`), conectar, negociar el MTU y emparejar (la primera vez).
2. Suscribirse a la característica de datos y recién entonces escribir `{"c":"hola"}` en la de órdenes. El `hola` del arranque no llega a quien se conecta después: no depender de él.
3. Si la conexión se cae, mostrar la radio como «desconectada» y reintentar cada 2 s; la C6 vuelve a anunciar en menos de un segundo.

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
- Si pasan más de 10 s sin ninguna línea, mostrar la radio como «sin respuesta». Si el puerto desaparece (o la conexión BLE se cae), mostrarla como «desconectada» y reintentar cada 2 s.
- Al abrir el puerto (o al suscribirse por BLE), mandar `{"c":"hola"}` y esperar la respuesta; no depender del `hola` del arranque.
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
