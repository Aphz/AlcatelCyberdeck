# AlcatelCyberdeck

Un cyberdeck latino en un alcatel de descarte.

El objetivo es convertir una tablet Alcatel OneTouch Pixi 3 (10) 8080 (MediaTek MT8127, 1 GB de RAM), de descarte, en un cyberdeck: Linux mainline con postmarketOS, montada en una carcasa de concha con teclado físico y manejada con el teclado. Una ESP32-C6 haría de radio auxiliar por USB, escaneando redes Wi-Fi y dispositivos BLE, y una app propia, Radar, los mostraría en vivo.

Hoy el kernel propio arranca en la tablet desde `recovery`, con Android intacto en `boot`, y la pantalla (con una variante experimental del device tree) y el táctil funcionan en una unidad. Lo demás está escrito y probado fuera de la tablet (ver Estado).

El plan completo, con decisiones, fases y riesgos, está en la spec: [`docs/ENTORNO-GRAFICO.md`](docs/ENTORNO-GRAFICO.md).

## Estado

Lo que se puede hacer sin la tablet está hecho. Lo demás espera una microSD y el OK del dueño para unas descargas.

| Pieza | Estado |
|---|---|
| Documentos: spec, protocolo, plan | Listos ([`docs/`](docs/)) |
| Protocolo y validador | Listos, con pruebas y datos de prueba ([`tools/`](tools/), [`fixtures/`](fixtures/)) |
| Firmware `deck-radio` | Compila y pasa las pruebas nativas. **No se ha probado en la placa** |
| Diseño visual | Listo: paleta, tipografía, formas y maquetas ([`docs/DISENO-VISUAL.md`](docs/DISENO-VISUAL.md)) |
| Paquete `deck-ui` | Escrito y probado en el Mac. **No se ha probado en la tablet** |
| Kernel y device tree | En el repo hermano [`Aphz/linux-a-alcatel`](https://github.com/Aphz/linux-a-alcatel). La rama `usb-doble-rol` (aún no publicada) agrega USB host (doble rol) y uinput: está compilada y **sin probar en la tablet** |
| Pila gráfica (Mesa con lima, sway, greetd) | **No ha corrido en la tablet** |
| Radar (Slint) | Pendiente |

## Qué falta y por qué

- **microSD.** No hay rootfs porque no hay tarjeta (hace falta una de 32 GB o más, clase A1). Sin ella no se puede empezar la fase 0: grabar el rootfs y la imagen, probar el arranque con Vol+ y Power, y probar el USB host con el hub. Hasta entonces, nada del entorno gráfico se prueba en la tablet.
- **Instalar los paquetes gráficos.** Pendiente, y necesita el rootfs. Bajar software exige avisar antes el nombre, la fuente y el tamaño, y esperar el «sí» del dueño (spec §6).
- **Radar.** Es una app en Rust con Slint. El Mac trae un Rust de 2020, así que hay que actualizarlo y bajar los crates de Slint. Las dos cosas esperan el OK del dueño. El protocolo, el validador y los datos de prueba ya dejan lista la parte de datos.

Las fases 0 a 6 están en la spec, §6.

## Cómo se organiza el repo

| Carpeta | Qué hay |
|---|---|
| [`docs/`](docs/) | La spec ([`ENTORNO-GRAFICO.md`](docs/ENTORNO-GRAFICO.md)), el protocolo ([`PROTOCOLO-RADIO.md`](docs/PROTOCOLO-RADIO.md)), el diseño visual con sus maquetas SVG ([`DISENO-VISUAL.md`](docs/DISENO-VISUAL.md), [`img/`](docs/img/)) y el plan de lo que se hizo sin la tablet ([`plan-implementacion.md`](docs/plan-implementacion.md)) |
| [`firmware/deck-radio/`](firmware/deck-radio/) | Firmware de la ESP32-C6 (PlatformIO, Arduino). Ver su [README](firmware/deck-radio/README.md) |
| [`pmos/deck-ui/`](pmos/deck-ui/) | Paquete de postmarketOS con sway, la barra, el lanzador, los avisos, la sesión con greetd y la consola de respaldo. Ver su [README](pmos/deck-ui/README.md) |
| [`tools/`](tools/) | [`validar_radio.py`](tools/validar_radio.py), que valida las líneas del protocolo, y [`gen_diseno.py`](tools/gen_diseno.py), que genera el diseño visual desde una plantilla |
| [`fixtures/radio/`](fixtures/radio/) | Sesiones de ejemplo del protocolo, una normal y una con ruido |

## Cómo correr las revisiones

Desde la raíz del repo:

```sh
python3 -I -m unittest discover -s tools -p 'test_*.py'      # validador del protocolo
sh pmos/deck-ui/test/test_deck_status.sh                     # deck-status contra un sysfs falso
python3 -I tools/gen_diseno.py . tools/diseno-plantilla.md   # regenera el diseño y revisa contrastes
```

Desde `firmware/deck-radio/`:

```sh
pio test -e native    # pruebas de lib/protocolo en el PC
pio run -e c6         # compila el firmware para la ESP32-C6
```

La primera vez, PlatformIO necesita red para bajar la plataforma, el core Arduino y Unity (detalles en el [README del firmware](firmware/deck-radio/README.md)). `gen_diseno.py` imprime `FALLAS: 0` si todos los contrastes cumplen, y si la paleta no cambió deja `docs/` igual que estaba.

## Seguridad

- El firmware **solo escanea**. No transmite tramas de ataque. El deck es para auditar redes propias.
- **Flashear lo hace el dueño del equipo**, con su OK en cada acción. Antes de flashear la ESP32-C6 por primera vez, el dueño respalda su firmware de fábrica con `esptool read_flash` (el comando está en el [README del firmware](firmware/deck-radio/README.md)).
- Este repo es público: no lleva números de serie, rutas personales ni datos de personas.

## Licencia

MIT, en [`LICENSE`](LICENSE). Del proyecto Cheip OS (GPL-3) solo se toman ideas de arquitectura: no se copia su código.
