# deck-radio

Firmware para la ESP32-C6 SuperMini del cyberdeck. Escanea redes Wi-Fi y dispositivos BLE y lo manda a la tablet por el USB nativo (USB Serial/JTAG), una línea JSON por mensaje. El formato está en [`docs/PROTOCOLO-RADIO.md`](../../docs/PROTOCOLO-RADIO.md).

**Solo escucha.** No transmite tramas de ataque. El barrido Wi-Fi es activo: manda los mismos *probe request* que cualquier teléfono que busca redes. El BLE es pasivo: no manda *scan requests*.

## Qué hace

- Al arrancar emite `hola` y queda escaneando `ambos` en todos los canales.
- Alterna un barrido Wi-Fi (asíncrono, unos 2 s) con uno BLE (5 s), porque en la C6 comparten la radio. Cada barrido termina con `fin`.
- BLE: a lo más una línea por segundo por `mac`.
- Cada 5 s emite `estado` con `vbat_mv: null` (todavía no hay divisor para medir la batería).
- Lee órdenes línea a línea: `hola`, `escanear`, `parar`, `canal` y `estado`. Responde `ok` o `error`.

Detalles que vale la pena saber:

- Un SSID que no es UTF-8 válido sale en `ssid_hex`, con `ssid` vacío.
- Un nombre BLE que no es UTF-8 válido sale vacío, porque el protocolo no tiene campo hexadecimal para BLE.
- Una línea que pasaría de 512 bytes no se emite. Un dato fuera del protocolo, como `rssi` 0 o un canal fuera de 1–14, tampoco.
- Si el host está conectado pero no lee y el buffer de salida (8 KB) se llena, la línea se bota al tiro, entera y sin esperar, para no trabar el bucle. El firmware cuenta esas líneas botadas (`descartadas` en `main.cpp`), pero el protocolo v1 no tiene un campo para informarlas. Nunca se manda media línea.
- Una MAC BLE gasta su segundo solo si su línea de verdad salió. Si se botó, el aviso siguiente de esa MAC puede salir.
- Un SSID con un byte 0 adentro se corta en ese byte: ESP-IDF entrega el SSID terminado en 0 y sin largo, así que no hay forma de saber qué venía después.
- `canal` afecta solo al Wi-Fi y vale desde el próximo barrido. Si la radio rechaza el canal pedido (por ejemplo el 14, según el país configurado), avisa una sola vez con `error`/`interno` y **vuelve a canal 0**, o sea, a recorrer todos.
- `parar` corta el barrido BLE en curso y deja que el Wi-Fi en curso termine.

## Estructura

- `lib/protocolo/`: arma los mensajes y lee las órdenes. Es C++ portable, sin Arduino, así que se prueba en el PC.
- `src/main.cpp`: Wi-Fi, BLE y USB, con el core Arduino ESP32 (3.3.x) y su librería BLE (NimBLE en la C6). No usa librerías externas.
- `test/test_protocolo/`: pruebas con Unity.

## Compilar y probar

```
pio run -e c6          # compila el firmware
pio test -e native     # pruebas de lib/protocolo en el PC
```

Con un clon recién hecho, PlatformIO necesita red una vez para bajar la plataforma `espressif32@8.0.0`, el core Arduino y Unity.

### Notas de compilación sin red (solo esta máquina)

Sirven solo para compilar sin red con paquetes que ya estén en disco. Nada de esto va al repo:

- `local.ini` (lo carga `extra_configs` e ignorado por git) agrega un `platform_packages` con `framework-arduinoespressif32-esp32c6-libs @ symlink://.local/esp32c6-libs`.
- `.local/esp32c6-libs/` (ignorada) es un envoltorio: un `package.json` (versión 3.3.12) más enlaces simbólicos a las libs C6 del core 3.3.12 que ya estaban instaladas en otra carpeta de PlatformIO.
- Unity se copió a mano a `.pio/libdeps/native/Unity` desde otro proyecto.
- **Efecto global:** PlatformIO deja el archivo `~/.platformio/packages/framework-arduinoespressif32-esp32c6-libs.pio-link` apuntando a este envoltorio. Mientras exista, cualquier otro proyecto Arduino para C6 con `espressif32@8.0.0` en esta máquina usa el mismo envoltorio, y si se borra `.local/` el enlace queda roto.
- **Para deshacerlo:** borra ese archivo `.pio-link` y después `local.ini` y `.local/`. La próxima compilación con red baja el paquete oficial.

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
