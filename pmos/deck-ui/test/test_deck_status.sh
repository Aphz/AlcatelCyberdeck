#!/bin/sh
# Prueba de deck-status (y deck-check) contra un sysfs y un /dev falsos.
# Uso: sh pmos/deck-ui/test/test_deck_status.sh
# Cada caso de sysfs-falso/ trae sys/, dev/ y esperado.json (escrito a mano
# desde docs/DISENO-VISUAL.md §5.1, no copiado de la salida del script).

aqui=$(cd "$(dirname "$0")" && pwd)
deck=$aqui/..
fallas=0

falla() {
	echo "FALLA: $*"
	fallas=$((fallas + 1))
}

# caso FECHA
probar() {
	c=$aqui/sysfs-falso/$1
	obtenido=$(DECK_SYSFS=$c/sys DECK_DEV=$c/dev DECK_FECHA=$2 sh "$deck/deck-status" --una-vez)
	esperado=$(cat "$c/esperado.json")
	if [ "$obtenido" = "$esperado" ]; then
		echo "ok   $1"
	else
		falla "$1"
		echo "  esperado: $esperado"
		echo "  obtenido: $obtenido"
	fi
	# Segunda opinión independiente de los textos esperados: que sea JSON válido
	if command -v python3 >/dev/null 2>&1; then
		printf '%s' "$obtenido" | python3 -I -c 'import json,sys; json.load(sys.stdin)' ||
			falla "$1: la salida no es JSON válido"
	fi
}

probar una-radio '2026 12 09 3 21:40'   # batería, brillo 0, wlan0, 1 radio
probar sin-bateria '1970 01 01 4 00:00' # sin batería, brillo máximo, sin wifi, 0 radios, hora ?
probar dos-radios '2026 01 05 1 08:09'  # carga, sin luz de fondo, 2 radios que no caben (cuenta) y un FTDI que no cuenta,
                                        # wifi wlx… (eth0 no tiene wireless/ y no cuenta)

# Modo bucle: cabecera del protocolo y primera línea con coma delante
# (tarda ~2 s: head cierra el tubo y deck-status sale en la siguiente escritura)
c=$aqui/sysfs-falso/una-radio
bucle=$(DECK_SYSFS=$c/sys DECK_DEV=$c/dev DECK_FECHA='2026 12 09 3 21:40' sh "$deck/deck-status" | head -n 4)
esperado_bucle=$(printf '{"version":1}\n[\n[]\n,%s' "$(cat "$c/esperado.json")")
if [ "$bucle" = "$esperado_bucle" ]; then echo "ok   bucle"; else falla "bucle"; echo "$bucle"; fi

# deck-check: calza (sin aviso) y no calza (aviso, igual sale con 0)
tmp=$(mktemp -d)
mkdir "$tmp/$(uname -r)"
salida=$(DECK_MODULOS=$tmp sh "$deck/deck-check" 2>&1) && [ -z "$salida" ] && echo "ok   deck-check calza" || falla "deck-check calza: $salida"
rmdir "$tmp/$(uname -r)"
salida=$(DECK_MODULOS=$tmp sh "$deck/deck-check" 2>&1) || falla "deck-check no salió con 0"
case $salida in *"no tiene módulos"*) echo "ok   deck-check no calza" ;; *) falla "deck-check no calza: $salida" ;; esac
rmdir "$tmp"

if [ "$fallas" -eq 0 ]; then
	echo "todo ok"
else
	echo "$fallas falla(s)"
	exit 1
fi
