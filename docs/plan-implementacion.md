# Plan de implementación — lo que se puede hacer sin la tablet

Spec: [`docs/ENTORNO-GRAFICO.md`](ENTORNO-GRAFICO.md) (v2) y [`docs/PROTOCOLO-RADIO.md`](PROTOCOLO-RADIO.md).

> **Nota:** Lo construido difiere en detalles del texto de las tareas (unidad propia en vez de drop-in, Wi-Fi por `wireless/`, JSON i3bar, menú de energía sin «Reiniciar»); la referencia es `pmos/deck-ui/README.md` y la spec.

## Global Constraints
- Los documentos y comentarios van en **español de Chile**, claros y sin relleno.
- **Sin datos privados en el repo**, que es público: ni números de serie, ni rutas personales (`/Users/...`), ni nombres de personas, ni IP de la casa. Las únicas IP permitidas son las de la red USB (`172.16.42.1` y `172.16.42.2`).
- El código propio va bajo licencia **MIT**. **No se copia código de Cheip OS**, que es GPL-3: solo se toman ideas.
- **Nada se descarga.** Si un comando necesita red (`pio` bajando paquetes, `cargo`, `apk`, `pip`), se detiene y se reporta BLOCKED con el nombre y el tamaño de lo que pide.
- **No se graba ningún dispositivo** (`esptool write`, mtkclient, `dd` a discos). Solo se compila.
- Las herramientas que ya hay en el Mac:
  - PlatformIO en `~/.platformio/penv/bin/pio`, con la plataforma `espressif32` 8.0.0, la toolchain `riscv32-esp`, el framework Arduino y la plataforma `native`.
  - Python 3, para usarlo siempre con `-I`.
  - La VM Colima con pmbootstrap. El kernel se compila con `colima ssh -- bash -lc 'pmbootstrap -y build --force linux-cyberdeck'`.
- Identidad visual propia (ver spec §4.8).
- Cada tarea se cierra con un commit en la rama actual. No se hace push.

### Task 1: Datos de prueba y validador del protocolo
**Archivos:** `fixtures/radio/sesion-normal.jsonl`, `fixtures/radio/sesion-ruido.jsonl`, `tools/validar_radio.py`, `tools/test_validar_radio.py`.

1. `tools/validar_radio.py` usa solo la biblioteca estándar.
   - `validar_linea(texto) -> (ok: bool, motivo: str)`: aplica el protocolo v1 a una línea de la ESP32 al host. Revisa el tipo `t`, los campos obligatorios con su tipo y sus rangos (`ch` de 1 a 14, `rssi` entero negativo, `auth` dentro del conjunto, longitud ≤ 512 bytes y los formatos de `bssid` y `mac`).
   - `resumen(lineas) -> dict`: devuelve el conteo por `t`, las líneas descartadas, la versión de `hola`, las redes Wi-Fi únicas por `bssid` y los dispositivos BLE únicos por `mac`.
   - CLI: `python3 -I tools/validar_radio.py ARCHIVO.jsonl` imprime el resumen. Sale con 0 si no hay líneas inválidas y con 1 si hay alguna.
2. `sesion-normal.jsonl`: un `hola`, 3 barridos de Wi-Fi con 40 redes distintas cada uno (la idea es poder probar el desplazamiento en Radar), 30 BLE, líneas `fin` y `estado` cada 5 s. Incluye un SSID con tildes, uno oculto (vacío) y uno con comillas escapadas. Todas las líneas son válidas.
3. `sesion-ruido.jsonl`: líneas cortadas a la mitad, texto que no es JSON, un `t` desconocido, un `ch` igual a 0, una línea de 600 bytes y un `hola` con `v` igual a 2.
4. `tools/test_validar_radio.py` usa unittest y cubre cada regla con un caso bueno y uno malo. Además comprueba que `sesion-normal` tiene 0 líneas inválidas y que `sesion-ruido` tiene exactamente las inválidas esperadas.

**Verificación:** `python3 -I -m unittest discover -s tools -p 'test_*.py'` pasa.

### Task 2: Firmware `deck-radio` para la ESP32-C6
**Archivos:** `firmware/deck-radio/platformio.ini`, `firmware/deck-radio/src/main.cpp`, `firmware/deck-radio/lib/protocolo/protocolo.h`, `firmware/deck-radio/lib/protocolo/protocolo.cpp`, `firmware/deck-radio/test/test_protocolo/test_main.cpp`, `firmware/deck-radio/README.md`.

1. `platformio.ini` tiene dos entornos:
   - `env:c6`: `platform = espressif32`, `board = esp32-c6-devkitc-1`, `framework = arduino`, y `build_flags = -DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`.
   - `env:native`: `platform = native`, solo para las pruebas de `lib/protocolo`.
   - No lleva `lib_deps`, porque nada se descarga: el JSON se escribe a mano.
2. `lib/protocolo` es C++ portable, sin Arduino.
   - Escapa cadenas a JSON (comillas, barra invertida y caracteres de control como `\u00XX`) y valida UTF-8. Si el SSID no es UTF-8 válido, usa `ssid_hex`.
   - Arma cada mensaje de `PROTOCOLO-RADIO.md` en un buffer de 512 bytes. Si no cabe, no lo emite.
   - Parsea las órdenes del host (`hola`, `escanear`, `parar`, `canal` y `estado`) con un parser mínimo para esos casos. Devuelve el código de error que indica el protocolo.
3. `main.cpp`:
   - Al arrancar emite `hola`.
   - Barre Wi-Fi en modo asíncrono, sin bloquear el bucle, y respeta `canal`.
   - Escanea BLE de forma pasiva con la API BLE del core Arduino ESP32, limitando a una línea por segundo por `mac`.
   - Emite `fin` y, cada 5 s, `estado` con `vbat_mv: null`.
   - Lee órdenes línea a línea por `Serial`.
   - No usa ninguna función que transmita tramas de ataque.
4. `test_main.cpp` usa Unity, que viene con PlatformIO. Prueba el escape, el UTF-8 inválido, los límites de 512 bytes y cada orden, buena y mala.
5. `README.md`: qué hace, cómo compilar (`pio run -e c6`) y cómo probar (`pio test -e native`). Dice que **antes de flashear hay que respaldar el firmware de fábrica** con `esptool read_flash`, y que flashear lo hace el dueño con su OK.

**Verificación:** `~/.platformio/penv/bin/pio run -e c6` compila y `~/.platformio/penv/bin/pio test -e native` pasa, ambos sin red. Si piden descargar algo: BLOCKED.

### Task 3: Diseño visual propio
**Archivos:** `docs/DISENO-VISUAL.md`, `docs/img/radar-maqueta.svg`, `docs/img/escritorio-maqueta.svg`.

1. Un lenguaje visual propio para el deck, pensado para uso en terreno, de noche o con sol, en una pantalla de 10" a 1280×800 y 149 ppi:
   - paleta con sus valores hex y la razón de contraste WCAG de cada par texto/fondo (mínimo 4,5:1 para el texto);
   - tipografía, que tiene que ser un paquete existente en Alpine (por ejemplo `font-dejavu`, `font-noto` o `font-jetbrains-mono`), con su tamaño en px y en pt;
   - formas, bordes y espaciado.
2. La distribución de:
   - la barra de estado (qué va a la izquierda, al centro y a la derecha, y cómo se ve el `?`);
   - el lanzador;
   - los avisos;
   - Radar (lista, filtro, canal, estado de la radio y contador de fps).
   Con una maqueta SVG para Radar y otra para el escritorio con terminal y barra.
3. Valores listos para copiar en las configs de sway (`client.*`, bar colors), foot, fuzzel y mako.
4. No puede parecerse a Cheip OS ni a la estética por defecto de sway o i3.

**Verificación:** el documento tiene todos los valores de 1 a 3; los SVG abren bien (`python3 -I -c "import xml.dom.minidom,sys;[xml.dom.minidom.parse(f) for f in sys.argv[1:]]" docs/img/*.svg`).

### Task 4: Paquete `deck-ui`
**Archivos:** todo dentro de `pmos/deck-ui/`:
- `APKBUILD`;
- `sway/config` y `sway/config.d/*.conf`;
- `deck-status` y `deck-check`, en sh POSIX;
- `deck-energia`, el menú de energía;
- `foot.ini`, `fuzzel.ini` y `mako/config`;
- `greetd/config.toml`;
- las unidades systemd `deck-sesion` (si hace falta), el drop-in de reinicio y `deck-respaldo@.service`;
- `ayuda-atajos.txt`;
- `test/test_deck_status.sh` y `test/sysfs-falso/…`.

1. `APKBUILD`:
   - `pkgname=deck-ui`, `arch=noarch` y `license=MIT`.
   - Depende de `sway`, `swaybg`, `swayidle`, `swaylock`, `foot`, `fuzzel`, `mako`, `greetd`, `tmux` y la fuente que elija la tarea 3.
   - Instala todo en las rutas del sistema: `/etc/sway`, `/etc/greetd`, `/usr/bin` y `/usr/lib/systemd/system`.
2. La config de sway:
   - Los **atajos exactos de la spec §4.1**, con Mod4.
   - `DECK_ROT` se define en un solo lugar (`/etc/deck/rotacion`, valor `90` por defecto) y se aplica a `output * transform`.
   - El táctil queda asociado a la salida con `input type:touch map_to_output`.
   - Teclado latam y us, que se alternan con `Super+Espacio`.
   - swayidle: a los 2 min baja el brillo, a los 5 min apaga la pantalla y bloquea.
   - La barra usa `status_command deck-status`, con los colores de la tarea 3.
3. `deck-status`:
   - Escribe una línea cada 2 s con: la batería o carga, leída de `/sys/class/power_supply/*/status` (o `?`); el brillo, leído de `/sys/class/backlight/*/brightness` y `max_brightness` (en %, o `?`); las radios, contando `/dev/serial/by-id/*`, con los nombres cortos `C6`, `CP210x` y `CH34x` según el by-id; la Wi-Fi USB, mirando si hay alguna interfaz `wlan*`; y la hora, que muestra `?` si el año es menor que 2026.
   - Las raíces se pueden cambiar con `DECK_SYSFS` y `DECK_DEV`, para las pruebas.
4. `deck-check`: compara `uname -r` con `/lib/modules/*`. Si no calzan, avisa por `notify-send` (o por el log) y sale con 0.
5. Arranque y respaldo, según la spec §5 D5:
   - greetd con `initial_session` (usuario `user`, comando `sway`);
   - drop-in con `Restart=on-failure`, `StartLimitIntervalSec=60`, `StartLimitBurst=3` y `OnFailure=deck-respaldo@tty2.service`;
   - `deck-respaldo@` pone un getty en `tty2` y cambia a esa consola con `chvt 2`;
   - `fbcon=rotate:` se documenta en el README, porque va en la cmdline del port y no en este paquete.
6. `deck-energia`: un menú con fuzzel en modo dmenu (Apagar, Reiniciar, Volver a Android y Cancelar). «Volver a Android» corre `systemctl reboot`, porque el arranque normal va a `boot`, que es Android.
7. `test/test_deck_status.sh`: ejecuta `deck-status --una-vez` contra un sysfs y un `/dev` falsos (con batería, sin batería, brillo 0 y máximo, 0, 1 y 2 radios) y compara la salida esperada.

**Verificación:** `sh -n` sobre cada script; `sh pmos/deck-ui/test/test_deck_status.sh` pasa; `shellcheck`, si está instalado, sin errores.

### Task 5: Kernel con USB doble rol (repo `linux-a-alcatel`)
**Repositorio:** `~/Documents/Proyectos/linux-a-alcatel`, rama nueva `usb-doble-rol` creada **desde `luz-de-fondo`**.

**Archivos:** `pmaports/linux-cyberdeck/config-cyberdeck.armv7`, `kernel/kernel-cyberdeck.fragment`, `pmaports/linux-cyberdeck/APKBUILD` (pkgrel y sha512), el DTS `dts/mt8127-alcatel-8080-panel-EXPERIMENTAL.dts` si hace falta, y `docs/HARDWARE.md`.

1. Cambios de config:
   - `CONFIG_USB_MUSB_DUAL_ROLE=y`, en lugar de `CONFIG_USB_MUSB_GADGET`;
   - `CONFIG_INPUT_UINPUT=y`;
   - `CONFIG_USB_ROLE_SWITCH=y`, si no está.
   - Hay que revisar con `make olddefconfig` en la VM que no se pierda el gadget: la red ECM y la consola serie tienen que seguir.
2. Revisar el nodo USB del DTS: tiene que tener `dr_mode = "otg"` y `usb-role-switch` (como el Fire 7). El rol inicial es **dispositivo**, para no perder la red de desarrollo. Hay que documentar cómo se pasa a host desde sysfs (`/sys/class/usb_role/*/role`), sabiendo que en host la alimentación la da el hub.
3. Compilar en la VM y comprobar que `CONFIG_USB_MUSB_DUAL_ROLE=y` y `CONFIG_INPUT_UINPUT=y` quedan en el `.config` final del paquete.
4. `docs/HARDWARE.md`: corregir «Estado en mainline». La pantalla y el táctil funcionan con la variante experimental, la luz de fondo está en la rama, y el USB host queda compilado sin probar.
5. Hacer commit en esa rama. **No grabar.**

**Verificación:** la compilación termina con `BUILD_RC=0` y los grep del `.config` instalado dan las dos opciones.

### Task 6: README del repo
**Archivos:** `README.md`.

Qué es el proyecto, en qué estado está (con un enlace a la spec), cómo se organiza el repo (`docs/`, `firmware/`, `pmos/`, `tools/` y `fixtures/`), la relación con `Aphz/linux-a-alcatel` y la licencia. Además: qué falta y por qué (microSD, descargas, Radar).

**Verificación:** todos los enlaces relativos apuntan a archivos que existen.

### Task 7: Radar en Slint (BLOQUEADA)
Necesita actualizar Rust (el Mac tiene 1.46, de 2020) y bajar los crates de Slint, y ambas cosas requieren el «sí» del dueño. Queda fuera de esta pasada.
