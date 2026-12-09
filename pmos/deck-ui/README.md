# deck-ui

Paquete de postmarketOS (edge, con systemd) con el entorno gráfico del cyberdeck: sway, la barra (`deck-status`), el lanzador fuzzel, los avisos de mako, la sesión con greetd y la consola de respaldo. La spec está en [`docs/ENTORNO-GRAFICO.md`](../../docs/ENTORNO-GRAFICO.md) y el aspecto en [`docs/DISENO-VISUAL.md`](../../docs/DISENO-VISUAL.md).

## Qué instala y dónde

Los archivos van planos junto al `APKBUILD`, como en pmaports, porque abuild copia cada `source` por su nombre base.

| Archivo | Ruta en el sistema |
|---|---|
| `deck-sway`, `deck-status`, `deck-check`, `deck-energia` | `/usr/bin/` |
| `sway.conf` | `/etc/sway/deck/config` |
| `colores.conf` | `/etc/sway/deck/config.d/colores.conf` |
| `rotacion` | `/etc/deck/rotacion` |
| `foot.ini`, `fuzzel.ini`, `mako.conf` | `/etc/deck/xdg/foot/foot.ini`, `/etc/deck/xdg/fuzzel/fuzzel.ini`, `/etc/deck/xdg/mako/config` |
| `greetd.toml` | `/etc/greetd/deck.toml` |
| `deck-sesion.service`, `deck-respaldo@.service` | `/usr/lib/systemd/system/` |
| `deck-ui.preset` | `/usr/lib/systemd/system-preset/80-deck-ui.preset` |
| `logind-deck-ui.conf` | `/usr/lib/systemd/logind.conf.d/deck-ui.conf` |
| `ayuda-atajos.txt` | `/usr/share/deck-ui/ayuda-atajos.txt` |

Los paquetes sway, greetd, foot y fuzzel ya traen su propio `/etc/sway/config`, `/etc/greetd/config.toml` y `/etc/xdg/…`. apk no deja que otro paquete los pise, así que `deck-ui` usa rutas propias:

- `deck-sway` lanza `sway -c /etc/sway/deck/config`;
- greetd se lanza con `--config /etc/greetd/deck.toml`;
- `deck-sway` antepone `/etc/deck/xdg` a `XDG_CONFIG_DIRS`, y así foot y fuzzel encuentran su config; mako se lanza con `-c`.

Una config en `~/.config/foot/` o en `~/.config/fuzzel/` sigue mandando sobre la del paquete. Falta comprobar en la fase 2 que foot y fuzzel de verdad toman la de `/etc/deck/xdg`: si no, fuzzel queda con `dpi-aware=auto` y la letra sale enorme.

## Giro de la pantalla

El giro se define en un solo archivo: `/etc/deck/rotacion`, con `90` (valor inicial), `270`, `180` o `0`. `deck-sway` lo lee al arrancar y escribe `$XDG_RUNTIME_DIR/deck-rot.conf` con `output * transform N`, que la config de sway incluye. El táctil queda asociado a la salida con `map_to_output`, así que gira con ella.

**La consola de texto no la gira este paquete.** `fbcon=rotate:N` va en la línea de comandos del kernel, en el port (`linux-a-alcatel`). Para que coincida con `/etc/deck/rotacion`:

| `/etc/deck/rotacion` | `fbcon=rotate:` |
|---|---|
| 90 | 1 |
| 180 | 2 |
| 270 | 3 |

Hay que confirmar en la tablet que el sentido de los dos giros calza.

## Arranque y respaldo

1. `deck-sesion.service` lanza greetd. greetd entra solo como `user` y corre `deck-sway`.
2. Si sway termina, greetd pasa a `default_session`, que es `false` y sale de inmediato, y greetd se cierra.
3. systemd reinicia la unidad (`Restart=always`, para no depender del código con que salga greetd). Su `RuntimeDirectory` se vacía, así que greetd vuelve a correr `initial_session`.
4. Si hay 3 arranques en 60 s, systemd deja de reiniciar y `OnFailure=` lanza `deck-respaldo@tty2.service`, que abre un getty en tty2 y cambia a esa consola con `chvt 2`.

Todo esto está **sin probar**. Se comprueba en la fase 3 con `kill -9` de sway varias veces seguidas. Hay que mirar en `journalctl -u deck-sesion`:

- que greetd se cierra cuando termina `default_session`;
- que greetd acepta la clave `runfile`;
- que con 3 arranques en 60 s la unidad queda en `failed` y se lanza el respaldo.

`StartLimitBurst=3` cuenta los arranques de la unidad dentro de 60 s, y el arranque inicial también es uno. Por eso, si las caídas pasan dentro de los primeros 60 s desde que se encendió, el deck llega a tty2 a la **tercera** caída. Si pasan más tarde, llega a la **cuarta**.

La unidad se habilita con el preset (`systemctl preset deck-sesion.service`, o `preset-all` al armar el rootfs).

## Apagar y volver a Android como `user`

El menú de energía (`deck-energia`, `Super+Shift+Q`) tiene **Apagar**, **Volver a Android** y **Cancelar**. No tiene «Reiniciar»: el port no tiene reboot-mode, así que un reinicio no puede pedir `recovery` y terminaría en Android igual que «Volver a Android». Se agrega cuando el port tenga reboot-mode.

`deck-energia` corre `systemctl poweroff` y `systemctl reboot` sin root. logind se los permite a una sesión local y activa, que es la que abre greetd, por la política que trae systemd (`org.freedesktop.login1.policy`, con `allow_active=yes`). Para eso hace falta polkit, que está en `depends`; no hace falta ninguna regla propia. Se comprueba en la fase 5 con el menú de energía.

## Prueba

```sh
sh pmos/deck-ui/test/test_deck_status.sh
```

Corre `deck-status --una-vez` contra los árboles falsos de `test/sysfs-falso/` y compara con `esperado.json`. Pasa con el `/bin/sh` del Mac. Está escrita para el `sh` de busybox también, pero ahí no se ha corrido. Las variables que usa la prueba también sirven a mano:

- `DECK_SYSFS` y `DECK_DEV` cambian `/sys` y `/dev`;
- `DECK_FECHA` reemplaza la salida de `date '+%Y %m %d %u %H:%M'`, por ejemplo `DECK_FECHA='2026 12 09 3 21:40'`;
- `DECK_MODULOS` cambia `/lib/modules` en `deck-check`.
