# Entorno gráfico del Cyberdeck — plan (v2, 2026-12-09)

Plan del entorno gráfico de la tablet Alcatel OneTouch Pixi 3 (10) 8080 (SoC MediaTek MT8127, 1 GB de RAM) como cyberdeck. La v1 la revisaron cinco revisores independientes: experiencia de uso, diseño, preparación para implementar, alcance y comprensión. Esta versión resuelve lo que encontraron. Las decisiones que tomó el autor están marcadas como **Decisión**. Las que le tocan al dueño del equipo están en §10.

## Glosario

| Término | Qué es |
|---|---|
| Deck | La tablet montada en una carcasa de concha, con la pantalla arriba y un teclado físico abajo |
| Puerto port | El kernel Linux mainline y el device tree propios de esta tablet, en el repo [`Aphz/linux-a-alcatel`](https://github.com/Aphz/linux-a-alcatel) |
| postmarketOS (pmOS) | Distribución Linux para teléfonos y tablets, basada en Alpine. Arma la imagen de arranque y el sistema |
| Imagen hito *N* | Imagen de arranque de 16 MB que se graba en la partición `recovery`. Cada una agrega una pieza al port. El detalle está en `linux-a-alcatel/docs/BITACORA.md` |
| LK | El bootloader de fábrica de MediaTek. Está bloqueado, no tiene fastboot y la imagen se graba con mtkclient |
| ESP32 | Microcontrolador con Wi-Fi y BLE. La ESP32-C6 también tiene 802.15.4. Hace de radio auxiliar por USB |
| BLS | Bloque de la pantalla del MT8127 que genera el PWM de la luz de fondo |
| OVL | Bloque de la pantalla del MT8127 que mezcla las capas. No rota 90° (ver R2) |
| Cheip OS | Proyecto de terceros (GPL-3): un sistema para el Lumia 735, con shell en Rust y Slint sobre postmarketOS. Sirve como **referencia de arquitectura**, no de estilo. No se copia su código |
| sway | Compositor Wayland con mosaico, manejado por teclado |
| Slint | Toolkit de interfaz en Rust que se usa para las apps propias del deck |

## 1. Objetivo

Que el deck encienda en un **entorno gráfico propio, fluido y manejable con teclado**, con la pantalla en horizontal, y que sirva para lo que el deck existe: radios (ESP32, Wi-Fi USB y, más adelante, LoRa y SDR), terminal y consulta sin conexión.

«Listo» (v1) significa:

1. **Arranque:** se enciende con **Vol+ y Power**, se elige *Recovery* en el menú de LK y el deck llega solo a sway en horizontal. Android queda intacto en `boot`, como hoy.
2. **Teclado:** la terminal, el lanzador, el panel de radios (Radar) y el cambio de ventana se manejan con el teclado físico. Los atajos están en §4.1 y hay una pantalla de ayuda.
3. **Fluidez:** se cumplen las metas de §7, medidas en la tablet.
4. **Radar:** muestra en vivo lo que reporta la ESP32-C6 (redes Wi-Fi y dispositivos BLE). Si se desconecta, vuelve sola al reconectarla y la interfaz no se congela.
5. **Recuperación:** si sway o la GPU fallan, el deck cae a una **consola de texto local**, rotada y usable con el teclado. Esa salida no depende de la red ni del USB en modo dispositivo.

### No-objetivos de la v1
- **Android dentro de Linux (Waydroid), módem y llamadas.** La tablet no tiene módem.
- **Audio.** La tablet no tiene códec con driver mainline. Por eso, el RTL-SDR se usa en la v1 para **decodificar** (por ejemplo rtl_433 o ADS-B) y no para escuchar. El audio por una tarjeta USB queda para después (§9).
- **Navegador web completo, mapas y Kiwix:** pasan a la fase 6, condicionados a medir la RAM (§6, R7).
- **Escribir un compositor propio:** ver D2.
- **Wi-Fi y Bluetooth internos (MT6627):** no tienen driver mainline.
- **Cifrado de la microSD:** queda como riesgo aceptado en la v1 (S3).

## 2. Estado de partida

**Verificado** quiere decir que se probó en la tablet y quedó escrito en `linux-a-alcatel/docs/BITACORA.md` o en `PANEL.md`.

| Pieza | Estado |
|---|---|
| Kernel 7.3 propio (`linux-cyberdeck`) | Verificado: arranca desde `recovery`, y Android sigue intacto en `boot` |
| Pantalla RM68200, MIPI-DSI, **800×1280 vertical** | Verificado con `mediatek-drm` en **una unidad**, en la variante `_panel_experimental=1` con el DTS `-panel-EXPERIMENTAL` (registros iguales a Android, 16 de 16; horas encendida). El DTS por defecto solo trae simpledrm. `HARDWARE.md` del repo todavía la marca «No funciona»: hay que actualizarlo (tarea 5 de `docs/plan-implementacion.md`) |
| Luz de fondo (PWM del BLS) | Driver registrado. Con el brillo máximo escribe lo mismo que Android con 255. No se ha probado subir y bajar el nivel a ojo. Está en la rama `luz-de-fondo` del repo del port |
| Táctil Goodix GT9271 | Verificado |
| Teclas del PMIC (Power) | El dispositivo de entrada `mtk-pmic-keys` existe. No se ha probado qué hace al apretar |
| GPU Mali-450 (`lima`) | El driver carga, pero **nunca ha dibujado nada** con Mesa |
| USB (MUSB) | Solo modo dispositivo (`CONFIG_USB_MUSB_GADGET=y`). **El modo host no está compilado** (tarea T5) |
| USB serie (`cp210x`, `ch341`, `cdc_acm`) | Compilados dentro del kernel, no como módulos |
| eMMC | Apagada en el DTS, porque no inicializaba. Quizá era el reloj de 26 MHz sin nombre, que ya se corrigió, pero no está probado |
| microSD | El nodo `mmc1` está compilado y **sin probar**: no hay tarjeta a mano |
| Sistema raíz (rootfs) | **No hay.** Hoy todo corre en el initramfs. El rootfs armado en la VM usa **systemd** |
| zram | `CONFIG_ZRAM=y`, con zstd |
| Consola de texto | `CONFIG_VT=y` y `CONFIG_FRAMEBUFFER_CONSOLE=y` |
| Wi-Fi USB | Adaptador sin identificar; el kernel no trae su driver |
| Hardware a mano | Teclado: sin definir (§10). Hub USB con fuente y cable OTG: sí. Varias ESP32, entre ellas la C6 SuperMini: sí. LoRa: sin confirmar. RTL-SDR: no figura en el inventario |
| Imagen de arranque | 15,6 MB de un tope de 16 MB (R5) |

## 3. Escenarios

| # | Escenario | Lo mínimo que tiene que pasar |
|---|---|---|
| E1 | Auditar las redes propias con la ESP32 | `Super+R` abre Radar. Muestra la lista en vivo, que se ordena por señal con `s` y se filtra con `/`. `c` fija un canal. Arriba, en un color aparte, se ve si la ESP32 está conectada |
| E2 | Terminal de trabajo (ssh, scripts) | `Super+Enter` abre `foot`. Las divisiones las hace el mosaico de sway. Para sesiones largas se usa tmux |
| E3 | Mensajería LoRa (fase 6, si hay hardware) | El cliente se abre desde el lanzador |
| E4 | Consulta sin conexión (fase 6, R7) | Kiwix y mapas, después de medir la RAM |
| E5 | SDR (fase 6, si hay dongle) | Decodificar con rtl_433 o ADS-B y ver el resultado en la terminal o en Radar. Sin audio |
| E6 | Estado de un vistazo | La barra muestra batería o carga, radios, Wi-Fi USB, brillo y hora. Lo que no se pueda medir aparece como `?` |
| E7 | Encender, apagar e inactividad | Encender: §1.1. Apagar: `Super+Shift+Q` abre un menú (apagar o volver a Android; «Reiniciar» vuelve cuando el port tenga reboot-mode). Tras 2 min sin usar baja el brillo, a los 5 min apaga la luz de fondo y bloquea con swaylock. Power corto: bloquea y apaga la pantalla. Power largo (10 s): apagado por hardware del PMIC |

## 4. Principios de uso

1. **El teclado primero.** Lo frecuente sale con una combinación con `Super`. Se eligió `Super` porque `AltGr` choca con la distribución latinoamericana. `Super+?` muestra todos los atajos. El táctil se puede usar para mirar y tocar, pero nunca hace falta.
2. **Horizontal, 1280×800.** El giro se configura en **un solo archivo**, `/etc/deck/rotacion` (90 o 270; el plan lo llama `DECK_ROT`). De ahí sale la transformación de salida de sway y el táctil (sway lo asocia a esa salida). La consola de texto se gira aparte, con `fbcon=rotate:` en la línea de comandos del kernel del port, que tiene que calzar con ese valor (tabla en `pmos/deck-ui/README.md`). Valor inicial: 90. Se confirma al montar la tablet en la carcasa.
3. **Legible.** La pantalla tiene 149 ppi. El texto base parte en 16 px y `foot` en 12 pt. Se valida en la fase 2 leyendo a la distancia de un notebook (unos 50 cm). Si no se lee, se agranda.
4. **Estado honesto.** Solo se muestra lo que se mide. Si un valor no se conoce, aparece `?`. Eso incluye la hora: si el año es anterior a 2026, porque no hay RTC confiable ni red, se muestra `?`.
5. **Respuesta en menos de 100 ms o progreso visible.** Al abrir una herramienta pesada, la barra muestra «abriendo…».
6. **Nunca a oscuras.** Si sway se cae, se reinicia; con 3 arranques de la unidad en 60 s, aparece la consola de texto en tty2. Como el arranque inicial también cuenta, eso pasa a la 3.ª caída si ocurren en los primeros 60 s desde el encendido, y a la 4.ª si ocurren después. Esa consola usa fbcon, no la GPU, así que funciona aunque falle lima. `Ctrl+Alt+F2` lleva ahí en cualquier momento.
7. **Sin red funciona todo.**
8. **Identidad propia.** La paleta, la tipografía y las formas se definen en `docs/DISENO-VISUAL.md` (tarea 3 de `docs/plan-implementacion.md`), con estilo propio y sin parecerse a Cheip OS ni a la estética por defecto de sway.

### 4.1 Atajos (v1)

| Atajo | Acción |
|---|---|
| `Super+Enter` | Terminal (`foot`) |
| `Super+D` | Lanzador |
| `Super+R` | Radar (panel de radios, binario `deck-radar`) |
| `Super+←↑→↓` / `Super+Shift+←↑→↓` | Mover el foco / mover la ventana |
| `Super+1…5` | Escritorios |
| `Super+F` | Pantalla completa |
| `Super+Q` | Cerrar la ventana |
| `Super+Shift+Q` | Menú de energía |
| `Super+L` | Bloquear (swaylock) |
| `Super+?` | Ayuda con los atajos |
| `Super+F5` / `Super+F6` | Bajar o subir el brillo |
| `Super+Espacio` | Cambiar de distribución de teclado (latam ↔ us) |
| `Ctrl+Alt+F2` | Consola de texto de respaldo |

## 5. Arquitectura y decisiones

```
 Apps propias (Slint): Radar · (v2: barra y lanzador propios)
 Herramientas: foot + tmux · rtl_433 · (fase 6: Meshtastic, Kiwix, mapas)
 sway + swaybar (estado: script deck-status) + lanzador + mako + swayidle/swaylock
 greetd (entra solo con el usuario «user») · systemd (reinicio y respaldo)
 Mesa: lima dibuja y mediatek-drm muestra (kmsro)
 Kernel linux-cyberdeck: DRM/KMS, lima, USB doble rol, uinput, zram
 postmarketOS (edge, systemd) con el rootfs en la microSD
```

### D0. Cómo se llega a Linux al encender
| Opción | A favor | En contra |
|---|---|---|
| **a. Vol+ y Power → menú de LK → Recovery** | No toca ninguna partición; Android sigue a mano | Una tecla más al encender; falta comprobarlo en esta unidad (el mensaje de `grabar_recovery.sh` lo describe) |
| b. Linux en `boot` y Android en `recovery` | Enciende directo a Linux | Rompe la regla de que Android queda intacto en `boot`; grabar `boot` tiene más riesgo |
| c. Que Android rebote solo a recovery | Enciende sin tocar teclas | Android arranca entero antes, se pierden unos 40 s y necesita root |

**Decisión: a.** Se prueba en la fase 0. La b la decide el dueño (§10.3).

### D1. Dónde vive el rootfs
| Opción | A favor | En contra |
|---|---|---|
| **a. microSD** | No toca Android; se cambia y listo; el lector ya está compilado | Hay que conseguir una tarjeta |
| b. Pendrive USB en el hub | No necesita tarjeta | Necesita USB host (T5) y ocupa un puerto del hub |
| c. eMMC, partición `userdata` | Ya está en la tablet | Borra los datos de Android; no se sabe si funciona |
| d. Red USB (NBD) | No necesita almacenamiento | El USB queda como dispositivo: no se pueden conectar teclado ni radios, que es justo lo que se quiere probar |

**Decisión: a, con b como respaldo.** Se descarta d porque impide probar el teclado. Mientras no haya tarjeta, se avanza en lo que no necesita la tablet (§6, «ahora»).

### D2. Compositor
| Opción | A favor | En contra |
|---|---|---|
| a. Compositor propio (smithay) | Control total | Meses de trabajo |
| **b. sway** | Pensado para teclado; maduro; dibuja con GLES2, que la Mali-450 soporta; rota la salida; poca RAM | La estética por defecto es genérica y hay que tematizarlo |
| c. cage (una sola app) | Lo más simple | Una app a la vez: no deja usar la terminal y Radar juntos |
| d. Weston | Ya está empaquetado | Incómodo con teclado |

**Decisión: b.** Respaldo si lima falla: sway con `WLR_RENDERER=pixman` (dibuja con la CPU). No hay un plan B barato aparte de ese. Si con pixman los fps quedan bajo la meta, se acepta para la terminal y Radar, que cambian poco, y se anota.

### D3. Qué se hace propio y qué se reutiliza
| Pieza | v1 | Por qué |
|---|---|---|
| Barra de estado | swaybar con el script propio `deck-status`, tematizado | Reserva su espacio en pantalla y no hay que probar layer-shell en Slint |
| Lanzador | `fuzzel`, tematizado (el respaldo es `bemenu`) | Está empaquetado en Alpine y se maneja con teclado |
| Avisos | `mako`, tematizado | Está empaquetado en Alpine |
| **Radar** | **App propia en Slint** | Es lo que no existe hecho y es el corazón del deck |
| Barra y lanzador propios en Slint | v2, después de una prueba de layer-shell | Si Slint no hace layer-shell, la barra propia no podría reservar su espacio |

**Cómo dibuja Slint:** se prueba primero FemtoVG (GLES2) y, si falla, el renderizador por software. Radar cuenta sus propios cuadros por segundo y los puede mostrar con `F12`.

### D4. Enlace con la ESP32
- **Firmware propio** `deck-radio` en la ESP32-C6. Solo **escanea**: Wi-Fi y BLE, sin transmitir ataques. Protocolo en [`docs/PROTOCOLO-RADIO.md`](PROTOCOLO-RADIO.md): líneas JSON por USB-CDC, con versión.
- **No hay un servicio aparte en la v1.** Radar lee el puerto serie en un hilo propio. Si la ESP32 deja de responder, la interfaz no se congela. Los puertos se abren por `/dev/serial/by-id/…`, que es un nombre estable aunque haya varias placas conectadas.
- La barra ve si hay radios conectadas con solo mirar `/dev/serial/by-id/`. No necesita ningún servicio.
- **Antes de flashear la C6 se respalda su firmware Ghost ESP** (`esptool read_flash`).
- Alternativas descartadas:
  - Ghost ESP o Marauder tal cual: usan menús de texto pensados para personas y son difíciles de leer desde otro programa.
  - Un servicio con socket: hoy tendría un solo consumidor; se agrega cuando haya un segundo.

### D5. Arranque de la sesión y respaldo
- `greetd` con `initial_session` entra solo como `user` y lanza sway.
- **Decisión:** `greetd` en lugar de `postmarketos-ui-sway`. Este último arrastra bluez, NetworkManager y audio, que pesan y no se usan.
- Unidad propia `deck-sesion.service` con `Restart=always` y `StartLimitBurst=3` en 60 s. Al llegar al límite, un `OnFailure=` pasa a tty2 con un getty en la consola de texto.

## 6. Fases

Cada fase se cierra con una prueba en la tablet, registrada en la bitácora. **Grabar o borrar** cualquier cosa en la tablet o en la ESP32 (mtkclient, `esptool`, escribir la microSD) lo prepara el agente y lo ejecuta el dueño, con un OK por cada acción. **Bajar software** necesita avisar antes el nombre, la fuente y el tamaño, y esperar el «sí».

| Fase | Qué | Prueba de «hecho» |
|---|---|---|
| **Ahora (sin tablet)** | Tareas 1–6 de `docs/plan-implementacion.md` (documentos, protocolo, firmware que compila, paquete `deck-ui` y kernel con USB doble rol); Radar (tarea 7) bloqueada por descargas | Cada tarea con su verificación (ver `docs/plan-implementacion.md`) |
| **0. Base** | Con la microSD: grabar el rootfs y la imagen; probar Vol+ y Power; USB host con el hub (que aparezcan el teclado y la ESP32) | `df` muestra la microSD como raíz; `lsusb` muestra el teclado y la C6 |
| **1. GPU** | Mesa con lima y `kmscube` | `kmscube` gira a 30 fps o más; `dmesg` sin errores de lima; `verificar_panel.py` sigue en 16 de 16 después del cambio de modo |
| **2. sway** | El paquete `deck-ui` con `/etc/deck/rotacion` | Los atajos de §4.1 funcionan con el teclado; el táctil toca donde se ve; se mide lo de §7 |
| **3. Arranque y respaldo** | greetd, systemd y tty2 | 3 arranques seguidos llegan solos a sway; `kill -9` de sway 4 veces seguidas termina en tty2 |
| **4. Radar** | Flashear la C6 (con OK y respaldo) y probar Radar | E1 completo; desconectar y reconectar la C6 se recupera en menos de 5 s |
| **5. Estado y energía** | El voltaje real y el comportamiento de E7 | `bat` cumple R8 (el estado de la batería propia, o `?` con el elevador hasta tener el divisor); swayidle y el botón Power funcionan como en E7 |
| **6. Herramientas** | rtl_433, Meshtastic, Kiwix y mapas, cada una cuando haya hardware y después de medir la RAM | Su escenario completo de principio a fin |

## 7. Cómo se mide «fluido»

| Medida | Meta | Cómo se mide |
|---|---|---|
| fps de `kmscube` (fase 1) | ≥ 30 | Lo que imprime `kmscube` |
| fps al desplazar Radar con 100 redes | ≥ 40, sin pausas de más de 100 ms | El contador propio de Radar (`F12`) y datos de prueba |
| Latencia de tecla a pantalla | < 100 ms | Video en cámara lenta (240 fps) con el teléfono |
| Arranque, desde el menú de LK hasta sway | < 40 s (se ajusta tras la primera medición) | Cronómetro y `systemd-analyze` |
| RAM con foot, Radar y sway | < 350 MB usados | La columna `used` de `free -m` |
| Abrir Radar | < 2 s | Cronómetro |

## 8. Riesgos

| # | Riesgo | Qué se hace |
|---|---|---|
| R1 | lima falla o es lenta en el MT8127 | La fase 1 es corta. Si falla: `pixman` (D2) y se miden los fps |
| R2 | El OVL no rota 90°, así que la composición final rota en cada cuadro. Con pixman lo hace la CPU | Medir en la fase 2 con lima y con pixman. Si con pixman no se llega a la meta, se acepta para la terminal y Radar |
| R3 | No hay microSD | Mientras tanto se trabaja en «Ahora» (sin tablet). Si no aparece una tarjeta, D1-b (pendrive) |
| R4 | 1 GB de RAM | zram (ya incluido); proteger sway y Radar con `OOMScoreAdjust=-500`; las herramientas pesadas, una a la vez |
| R5 | La imagen de arranque está en 15,6 MB de 16 MB | Comprimir el initramfs con zstd o xz (`deviceinfo_mkinitfs`) y medir. El initramfs-extra va a la partición de arranque de la microSD |
| R6 | El kernel va grabado en `recovery` y sus módulos viven en la microSD, así que pueden quedar en versiones distintas | Fijar la versión de `linux-cyberdeck` en el rootfs. Al arrancar, `deck-check` compara `uname -r` con `/lib/modules` y avisa si no calzan |
| R7 | Kiwix y los mapas necesitan un motor web o un visor que pueden romper el presupuesto de RAM | Fase 6: probar kiwix-serve con un navegador WebKitGTK liviano, y medir antes de adoptarlo |
| R8 | La batería del deck final va con un elevador externo (§3 «Alimentación» del diseño de hardware del deck, un documento de trabajo que no está en este repo; no es `docs/DISENO-VISUAL.md`), así que el bq24158 puede decir «cargando» sin que sea cierto | Mientras la tablet use su batería propia, `bat` sale de `power_supply/*/status`; con el elevador externo del deck pasa a `?` hasta tener el divisor en la ESP32 |
| R9 | Sin sensor de tapa, al cerrar la concha se pueden apretar teclas | swayidle bloquea a los 5 min. `Super+L` bloquea a mano. A futuro, un sensor de efecto Hall en la ESP32 |
| R10 | Que `mediatek-drm` deje de funcionar en otra unidad, porque solo se probó en una | Correr `verificar_panel.py` en cada unidad nueva antes de dejarla usar KMS. El respaldo es simpledrm, con composición por CPU |

### Seguridad
| # | Riesgo | Qué se hace |
|---|---|---|
| S1 | El telnet de depuración sin clave (puerto 23) | Solo en las imágenes de desarrollo (`pmos.debug-shell`). La de uso no lo trae |
| S2 | Acceso remoto por Wi-Fi USB | Solo SSH con llave, sin claves; está apagado por defecto |
| S3 | La microSD no va cifrada y la sesión entra sola | swaylock al quedar inactivo y con el botón Power. Cifrar con LUKS queda para la v2 (riesgo aceptado en la v1) |
| S4 | Órdenes hacia la radio | El firmware v1 solo escanea. Cualquier orden que transmita pide confirmación en Radar |

## 9. Después de la v1
- Barra y lanzador propios en Slint, si pasa una prueba de layer-shell.
- Audio por una tarjeta USB (`CONFIG_SND_USB_AUDIO`).
- LUKS en la microSD.
- Probar si la eMMC funciona, solo leyendo.

## 10. Lo que decide el dueño
1. **Teclado:** ¿USB por el hub o Bluetooth? Bluetooth necesita un adaptador USB y BlueZ. La v1 supone **USB**.
2. **microSD:** conseguir una de 32 GB o más, clase A1. Es lo único que bloquea la fase 0.
3. **D0-b:** ¿pasar Linux a `boot`? La v1 dice que no.
4. ¿Distribución de teclado latam o us? La v1 trae **latam**, y `Super+Espacio` cambia entre las dos.
