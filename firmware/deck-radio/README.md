# deck-radio

Firmware para la ESP32-C6 SuperMini del cyberdeck. Escanea redes Wi-Fi y dispositivos BLE y lo manda a la tablet, una línea JSON por mensaje, por el USB nativo (USB Serial/JTAG, para desarrollo) y por BLE GATT (el deck final: la tablet tiene un solo puerto USB). Los dos transportes funcionan a la vez y llevan lo mismo. El formato está en [`docs/PROTOCOLO-RADIO.md`](../../docs/PROTOCOLO-RADIO.md).

**Solo escucha.** No transmite tramas de ataque. El barrido Wi-Fi es activo: manda los mismos *probe request* que cualquier teléfono que busca redes. El BLE es pasivo: no manda *scan requests*.

## Qué hace

- Al arrancar emite `hola` y queda escaneando `ambos` en todos los canales.
- Alterna un barrido Wi-Fi (asíncrono, unos 2 s) con uno BLE (5 s), porque en la C6 comparten la radio. Cada barrido termina con `fin`.
- BLE: a lo más una línea por segundo por `mac`.
- Cada 5 s emite `estado` con `vbat_mv: null` (todavía no hay divisor para medir la batería).
- Lee órdenes línea a línea, por USB o por BLE: `hola`, `escanear`, `parar`, `canal` y `estado`. Responde `ok` o `error`, por los dos transportes.
- Cada línea sale por todos los transportes con host: el puerto USB abierto y el central BLE suscrito.

Detalles que vale la pena saber:

- Un SSID que no es UTF-8 válido sale en `ssid_hex`, con `ssid` vacío.
- Un nombre BLE que no es UTF-8 válido sale vacío, porque el protocolo no tiene campo hexadecimal para BLE.
- Una línea que pasaría de 512 bytes no se emite. Un dato fuera del protocolo, como `rssi` 0 o un canal fuera de 1–14, tampoco.
- Si el host está conectado pero no lee y el buffer de salida (8 KB) se llena, la línea se bota al tiro, entera y sin esperar, para no trabar el bucle. El firmware cuenta esas líneas botadas (`descartadas` en `main.cpp`), pero el protocolo v1 no tiene un campo para informarlas. Nunca se manda media línea.
- Una MAC BLE gasta su segundo solo si su línea de verdad salió. Si se botó, el aviso siguiente de esa MAC puede salir.
- Un SSID con un byte 0 adentro se corta en ese byte: ESP-IDF entrega el SSID terminado en 0 y sin largo, así que no hay forma de saber qué venía después.
- `canal` afecta solo al Wi-Fi y vale desde el próximo barrido. Si la radio rechaza el canal pedido (por ejemplo el 14, según el país configurado), avisa una sola vez con `error`/`interno` y **vuelve a canal 0**, o sea, a recorrer todos.
- `parar` corta el barrido BLE en curso y deja que el Wi-Fi en curso termine.

## BLE GATT

El detalle (UUID, MTU, fragmentación, seguridad, coexistencia) está en la sección [Transporte BLE](../../docs/PROTOCOLO-RADIO.md#transporte-ble-gatt) del protocolo. En corto:

- Anuncia como `deck-radio` con un servicio propio: una característica de órdenes (la tablet escribe) y una de datos (la C6 notifica las mismas líneas JSON). Una sola conexión a la vez.
- Escribir y suscribirse exigen enlace cifrado: hay que emparejar con vinculación. Es **Just Works** (sin pantalla ni teclado no se puede comparar un código), o sea, **sin protección contra un intermediario en el primer emparejamiento**. Los riesgos están en el protocolo; el principal: quien se empareje primero ve todos los barridos y manda órdenes.
- Las líneas se fragmentan según el MTU negociado (pide 247) y el host las junta hasta el `\n`. Las órdenes se juntan igual, con un lector aparte del USB.
- Con un central conectado, el barrido BLE baja a una ventana de 40 ms cada 160 ms y entre barridos Wi-Fi hay 250 ms de pausa; el timeout de supervisión que pide es de 6 s. Los valores están al principio de `src/ble_gatt.cpp` y `src/main.cpp`.
- **Sin probar en la placa:** el emparejamiento con una tablet real, el MTU que se negocia y la coexistencia con el escaneo se validan recién al flashear. El USB sigue igual que antes.

## Estructura

- `lib/protocolo/`: arma los mensajes y lee las órdenes (el mismo `LectorLineas` junta las líneas del USB y las del BLE). Es C++ portable, sin Arduino, así que se prueba en el PC.
- `lib/transporte/`: la cola de salida (solo entran líneas enteras) y el largo de cada fragmento según el MTU. También portable.
- `src/main.cpp`: Wi-Fi, escaneo BLE y USB, con el core Arduino ESP32 (3.3.x) y su librería BLE (NimBLE en la C6). No usa librerías externas.
- `src/ble_gatt.cpp`: el servidor GATT (servicio, seguridad, notificaciones, anuncio).
- `test/test_protocolo/` y `test/test_transporte/`: pruebas con Unity.

## Compilar y probar

```
pio run -e c6          # compila el firmware
pio test -e native     # pruebas de lib/protocolo y lib/transporte en el PC
```

Con un clon recién hecho, PlatformIO necesita red una vez para bajar la plataforma `espressif32@8.0.0`, el core Arduino y Unity.

Para compilar sin red hace falta tener ya instalados los paquetes de PlatformIO.

Para revisar las líneas con el validador del repo:

```
DECK_RADIO_MUESTRAS=/tmp/muestras.jsonl pio test -e native
python3 -I ../../tools/validar_radio.py /tmp/muestras.jsonl
```

## Flashear

**Antes de flashear por primera vez, respalda el firmware de fábrica.** La SuperMini trae 4 MB de flash:

```
esptool --chip esp32c6 --port /dev/ttyACM0 read_flash 0 0x400000 respaldo-fabrica-c6.bin
```

Guarda ese archivo fuera del repo. Flashear lo hace el dueño del equipo, con su OK (`pio run -e c6 -t upload`). Ninguna herramienta automática debe flashear por su cuenta.

## Licencia

MIT, como el resto del repositorio.
