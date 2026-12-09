# Uso: python3 -I tools/gen_diseno.py . tools/diseno-plantilla.md  (regenera DISENO-VISUAL.md y las maquetas, y revisa contrastes)
"""Genera docs/img/*.svg y rellena docs/DISENO-VISUAL.md desde la plantilla.
Fuente única de la paleta: si cambia un color, se cambia acá y se vuelve a correr."""
import re, sys, os
from xml.sax.saxutils import escape

REPO = sys.argv[1]
PLANTILLA = sys.argv[2]

def lum(h):
    h = h.lstrip('#'); c = [int(h[i:i+2], 16)/255 for i in (0, 2, 4)]
    c = [x/12.92 if x <= 0.04045 else ((x+0.055)/1.055)**2.4 for x in c]
    return 0.2126*c[0] + 0.7152*c[1] + 0.0722*c[2]
def cr(a, b):
    la, lb = sorted((lum(a), lum(b)), reverse=True); return (la+0.05)/(lb+0.05)
assert abs(cr('#000000', '#ffffff')-21) < 1e-9 and abs(cr('#777777', '#ffffff')-4.48) < 0.01

T = {
 'noche': dict(fondo='#17130F', fondo2='#221C16', fondo3='#2F271F', linea='#7A6856',
   texto='#EDE4D3', texto2='#B4A68F', cobre='#DB8C52', achiote='#E6B547',
   cochinilla='#F2737F', crisocola='#63C7B2', anil='#93A6EC'),
 'sol': dict(fondo='#F4EDDE', fondo2='#E8DFCC', fondo3='#DACDB4', linea='#887760',
   texto='#18130E', texto2='#4D4134', cobre='#84400F', achiote='#6E5200',
   cochinilla='#A1213A', crisocola='#145F54', anil='#34479A'),
}
ANSI = {
 'noche': ['#2F271F','#F2737F','#9CC46E','#E6B547','#93A6EC','#D99AD0','#63C7B2','#B4A68F',
           '#A0927D','#F7A0A8','#BEDB97','#F2D27E','#B8C6F5','#EBC0E5','#9ADDCF','#EDE4D3'],
 'sol':   ['#F4EDDE','#A1213A','#3D6B1E','#6E5200','#34479A','#8A2E7E','#145F54','#4D4134',
           '#5E5142','#B83A4E','#46752A','#7F5F00','#4458B0','#A03F93','#1B7466','#2E261D'],
}
TEXTOS = ['texto', 'texto2', 'cobre', 'achiote', 'cochinilla', 'crisocola', 'anil']
FONDOS = ['fondo', 'fondo2', 'fondo3']
PLACAS = [('cobre', 'foco de ventana y pestaña, escritorio actual, selección del lanzador y de foot'),
          ('crisocola', 'radio «conectada»'),
          ('achiote', 'radio «sin respuesta», modo de atajos de sway'),
          ('cochinilla', 'radio «desconectada» o «versión no soportada», ventana y escritorio urgentes')]
NO_TEXTO = [('linea', 'fondo', 'borde de ventana sin foco, divisores, marco de teclas'),
            ('linea', 'fondo2', 'divisores dentro de paneles'),
            ('cobre', 'fondo', 'borde de la ventana con foco, lomo de la fila elegida'),
            ('achiote', 'fondo2', 'marco del casillero `?`')]
fallas = []
def chk(r, minimo, que):
    if r < minimo: fallas.append(f'{que}: {r:.2f} < {minimo}')
    return f'{r:.1f}'.replace('.', ',')

N = dict(fondo='fondo', fondo2='fondo-2', fondo3='fondo-3', linea='línea', texto='texto', texto2='texto-2',
    cobre='cobre', achiote='achiote', cochinilla='cochinilla', crisocola='crisocola', anil='añil')
nombre = N

def tabla_paleta():
    usos = dict(fondo='fondo general, terminal, listas de Radar', fondo2='barra, avisos, lanzador, cabeceras de Radar',
        fondo3='fila elegida, escritorio y pestaña activos sin foco', linea='bordes sin foco, divisores, marcos (no se usa para texto)',
        texto='texto principal', texto2='etiquetas y datos secundarios', cobre='acento: foco, selección, placas, prompt',
        achiote='aviso y dato desconocido `?`', cochinilla='error, desconectado, urgente', crisocola='bien, conectado',
        anil='azul de la terminal (ANSI 4) y enlaces')
    filas = ['| Token | Noche | Sol | Uso |', '|---|---|---|---|']
    for k in T['noche']:
        filas.append(f"| `{nombre[k]}` | `{T['noche'][k]}` | `{T['sol'][k]}` | {usos[k]} |")
    return '\n'.join(filas)

def tabla_contraste():
    out = []
    for tema, p in T.items():
        out.append(f'**{tema.capitalize()}** — texto (filas) sobre fondo (columnas):\n')
        out.append('| | fondo | fondo-2 | fondo-3 |'); out.append('|---|---|---|---|')
        for t in TEXTOS:
            out.append(f'| {N[t]} | ' + ' | '.join(chk(cr(p[t], p[f]), 4.5, f'{tema} {t}/{f}') for f in FONDOS) + ' |')
        out.append('')
        out.append('| Placa: texto `fondo` sobre… | Razón | Dónde |'); out.append('|---|---|---|')
        for bg, donde in PLACAS:
            out.append(f'| {N[bg]} | {chk(cr(p["fondo"], p[bg]), 4.5, f"{tema} fondo/{bg}")} | {donde} |')
        out.append('')
        out.append('| Sin texto (mínimo 3:1) | Razón | Dónde |'); out.append('|---|---|---|')
        for a, b, donde in NO_TEXTO:
            out.append(f'| {N[a]} sobre {N[b]} | {chk(cr(p[a], p[b]), 3.0, f"{tema} {a}/{b}")} | {donde} |')
        out.append('')
        A = ANSI[tema]
        rs = [chk(cr(c, p['fondo']), 4.5, f'{tema} ANSI {i}') for i, c in enumerate(A) if i]
        out.append('ANSI 1–15 como texto sobre `fondo`: ' + ' · '.join(f'{i}: {r}' for i, r in zip(range(1, 16), rs)) + '\n')
        rs = [chk(cr(A[0], A[i]), 4.5, f'{tema} ANSI 0/{i}') for i in range(1, 8)]
        out.append('ANSI 0 como texto sobre ANSI 1–7 de fondo (barra de tmux, htop): ' + ' · '.join(f'{i}: {r}' for i, r in zip(range(1, 8), rs)) + '\n')
    return '\n'.join(out)

def bloque_sway(tema):
    p = T[tema]
    return f"""```
# pmos/deck-ui/colores.conf (/etc/sway/deck/config.d/colores.conf) — tema {tema}
default_border pixel 3
default_floating_border pixel 3
gaps inner 4
font pango:Fira Mono 12
titlebar_padding 8 4
output * bg {p['fondo']} solid_color

# clase                 borde   fondo   texto   indicador hijo
client.focused          {p['cobre']} {p['cobre']} {p['fondo']} {p['crisocola']} {p['cobre']}
client.focused_inactive {p['fondo3']} {p['fondo3']} {p['texto']} {p['fondo3']} {p['linea']}
client.unfocused        {p['fondo2']} {p['fondo2']} {p['texto2']} {p['fondo2']} {p['linea']}
client.urgent           {p['cochinilla']} {p['cochinilla']} {p['fondo']} {p['cochinilla']} {p['cochinilla']}
client.placeholder      {p['fondo']} {p['fondo']} {p['texto']} {p['fondo']} {p['fondo']}

bar {{
    position top
    height 30
    font pango:Fira Mono 12
    status_command deck-status
    workspace_min_width 36
    status_edge_padding 12
    colors {{
        background {p['fondo2']}
        statusline {p['texto']}
        separator  {p['linea']}
        #                  borde   fondo   texto
        focused_workspace  {p['cobre']} {p['cobre']} {p['fondo']}
        active_workspace   {p['fondo3']} {p['fondo3']} {p['texto']}
        inactive_workspace {p['fondo2']} {p['fondo2']} {p['texto2']}
        urgent_workspace   {p['cochinilla']} {p['cochinilla']} {p['fondo']}
        binding_mode       {p['achiote']} {p['achiote']} {p['fondo']}
    }}
}}
```"""

def bloque_foot(tema):
    p = T[tema]; a = [c.lstrip('#') for c in ANSI[tema]]
    reg = '\n'.join(f'regular{i}={a[i]}' for i in range(8))
    bri = '\n'.join(f'bright{i}={a[8+i]}' for i in range(8))
    cab = f"""[main]
font=Fira Mono:size=12
dpi-aware=no
pad=8x8

""" if tema == 'noche' else ''
    return f"""```ini
# pmos/deck-ui/foot.ini — tema {tema}
{cab}[colors]
foreground={p['texto'][1:]}
background={p['fondo'][1:]}
{reg}
{bri}
selection-foreground={p['fondo'][1:]}
selection-background={p['cobre'][1:]}
```"""

def bloque_fuzzel(tema):
    p = T[tema]; h = lambda k: p[k][1:] + 'ff'
    cab = """[main]
font=Fira Mono:size=12
dpi-aware=no
prompt="/ "
icons-enabled=no
anchor=top
y-margin=8
width=40
lines=8
horizontal-pad=16
vertical-pad=12
inner-pad=8

[border]
width=2
radius=0

""" if tema == 'noche' else ''
    return f"""```ini
# pmos/deck-ui/fuzzel.ini — tema {tema}
{cab}[colors]
background={h('fondo2')}
text={h('texto')}
prompt={h('cobre')}
input={h('texto')}
match={h('cobre')}
selection={h('cobre')}
selection-text={h('fondo')}
selection-match={h('fondo')}
border={h('cobre')}
```"""

def bloque_mako(tema):
    p = T[tema]
    cab = f"""font=Fira Mono 12
border-size=2
border-radius=0
padding=12
margin=8
width=360
anchor=top-right
default-timeout=6000
max-visible=3
markup=1
format=<span foreground="{p['texto2']}">%a</span>\\n<b>%s</b>\\n%b
""" if tema == 'noche' else f"""format=<span foreground="{p['texto2']}">%a</span>\\n<b>%s</b>\\n%b
"""
    return f"""```ini
# pmos/deck-ui/mako.conf (/etc/deck/xdg/mako/config) — tema {tema}
{cab}background-color={p['fondo2']}
text-color={p['texto']}
border-color={p['cobre']}

[urgency=low]
border-color={p['linea']}
default-timeout=4000

[urgency=critical]
border-color={p['cochinilla']}
default-timeout=0
```"""

# ---------- SVG ----------
P = T['noche']
FAM = "Fira Mono, DejaVu Sans Mono, monospace"
CH = 9.6  # avance de Fira Mono a 16 px

class S:
    def __init__(s): s.o = []
    def rect(s, x, y, w, h, fill='none', stroke=None, sw=1):
        st = f' stroke="{stroke}" stroke-width="{sw}"' if stroke else ''
        s.o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}"{st}/>')
    def line(s, x1, y1, x2, y2, c, sw=1):
        s.o.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{c}" stroke-width="{sw}"/>')
    def text(s, x, y, t, fill, w=400, anchor='start', size=16):
        a = '' if anchor == 'start' else f' text-anchor="{anchor}"'
        wt = '' if w == 400 else f' font-weight="{w}"'
        s.o.append(f'<text x="{x}" y="{y}" fill="{fill}"{a}{wt} font-size="{size}">{escape(t)}</text>')
    def raw(s, t): s.o.append(t)
    def svg(s, titulo):
        return ('<?xml version="1.0" encoding="UTF-8"?>\n'
                f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1280 800" width="1280" height="800" '
                f'font-family="{FAM}" font-size="16" xml:space="preserve">\n<title>{escape(titulo)}</title>\n'
                f'<rect width="1280" height="800" fill="{P["fondo"]}"/>\n' + '\n'.join(s.o) + '\n</svg>\n')

MARCO = 2*(1 + 3)  # swaybar (render.c): un bloque con borde suma 1 px de borde y 3 px de margen por lado

def marco(s, x, y_sup, alto, valor='?'):
    """Bloque " ? " con marco achiote como lo dibuja swaybar: 3 px de margen entre el texto y el borde."""
    w = (len(valor)+2)*CH + MARCO
    s.rect(x+0.5, y_sup+0.5, w-1, alto-1, stroke=P['achiote'])
    s.text(x + MARCO/2 + CH, y_sup + alto/2 + 6, valor, P['achiote'])
    return w

def casillero(s, x, y, etiqueta, valor='?'):
    """Etiqueta en texto-2 y valor desconocido en un marco achiote de 1 px."""
    s.text(x, y, etiqueta, P['texto2'])
    vx = x + (len(etiqueta)+1)*CH
    return vx + marco(s, vx, y-17, 24, valor)

# barra: bloques de la derecha (etiqueta, ancho total en caracteres), separación y borde
BLOQUES = [('radio', 14), ('wifi', 10), ('luz', 8), ('bat', 12)]  # "radio C6 CH34x" (o "radio 3 radios"), "wifi wlan0", "luz 100%", "bat descarga"
SEP, EDGE = 16, 12
BARRA_D = EDGE + len(BLOQUES)*SEP + sum(a for _, a in BLOQUES)*CH  # todo lo que queda a la derecha de la hora
BARRA_W = 1280 - 2*BARRA_D
assert BARRA_W >= len('21:40 · abriendo radar…')*CH  # el aviso «abriendo…» cabe sin correr la hora
ANCHO_SIN = 3*CH + MARCO  # bloque " ? " con marco
ETIQUETA_PX = {et: round(a*CH - ANCHO_SIN) for et, a in BLOQUES}  # min_width de la etiqueta cuando el valor es ?
for et, a in BLOQUES:  # con valor o con ?, el indicador mide lo mismo (medio px de redondeo)
    assert abs(ETIQUETA_PX[et] + ANCHO_SIN - a*CH) <= 0.5, et
# hora ?: el hueco tras el bloque deja el centro del marco en x = 640
HUECO_HORA = 1280 - (BARRA_D - SEP) - 640 - ANCHO_SIN/2
assert abs(1280 - (BARRA_D - SEP) - HUECO_HORA - ANCHO_SIN/2 - 640) < 0.01

def barra(s, escritorios, foco):
    s.rect(0, 0, 1280, 30, P['fondo2'])
    x = 0
    for e in escritorios:
        if e == foco:
            s.rect(x, 0, 36, 30, P['cobre']); s.text(x+18, 21, e, P['fondo'], 400, 'middle')
        else:
            s.text(x+18, 21, e, P['texto2'], 400, 'middle')
        x += 36
    # centro: bloque de hora de BARRA_W px que termina en 1280 − BARRA_D (ver §5.1)
    assert abs((1280 - BARRA_D - BARRA_W/2) - 640) < 0.01
    s.text(640, 21, 'mié 09 dic 21:40', P['texto'], 400, 'middle')
    # derecha: pares etiqueta+valor con el ancho fijo de BLOQUES
    x = 1280 - BARRA_D + SEP
    for (et, ancho), val, col in zip(BLOQUES, ['C6', 'no', '60%', None], [P['crisocola'], P['texto'], P['texto'], None]):
        if val is None:  # valor desconocido: etiqueta de ETIQUETA_PX alineada a la derecha y bloque con marco
            s.text(x + ETIQUETA_PX[et], 21, et + ' ', P['texto2'], 400, 'end')
            fin = x + ETIQUETA_PX[et] + marco(s, x + ETIQUETA_PX[et], 1, 28)
            assert abs(fin - (x + ancho*CH)) <= 0.5
        else:
            s.text(x, 21, et, P['texto2']); s.text(x + (len(et)+1)*CH, 21, val, col)
        x += ancho*CH + SEP
    assert abs(x - SEP - (1280 - EDGE)) < 0.01

def senal(s, x, y, rssi, elegido=False):
    """Regla de señal: pista de 48 px de −100 a −30 dBm con marcas cada 10 dBm."""
    s.rect(x, y-9, 48, 6, P['fondo3'] if not elegido else P['fondo2'])
    largo = max(2, min(48, round((rssi+100)/70*48)))
    s.rect(x, y-9, largo, 6, P['cobre'])
    for i in range(1, 7):  # en la fila elegida (fondo-3) la línea no llega a 3:1
        s.line(x + i*48/7, y-1, x + i*48/7, y+1, P['texto2'] if elegido else P['linea'])
    s.text(x+90, y, f'{rssi}', P['texto'], 400, 'end')

WIFI = [('casa','12:34:56:78:9a:bc',6,-41,'wpa2',1), ('taller','02:5e:10:a3:44:01',1,-48,'wpa3',1),
 (None,'0a:f2:31:00:7c:19',6,-55,'wpa2',2), ('invitados','02:5e:10:a3:44:02',1,-57,'open',1),
 ('Biblioteca Pública','1e:08:c4:22:90:3d',11,-63,'wpa2-ent',3), ('pasillo-2','16:9b:7e:55:01:aa',11,-66,'wpa2',2),
 ('cámara-patio','06:aa:13:5c:e0:42',3,-68,'wep',4), ('depto 302','2a:61:0f:88:b2:17',9,-70,'wpa2',2),
 ('hex:c328a0','3e:77:91:04:d5:60',4,-72,'wpa',5), ('Cafe Norte','02:c4:9a:11:6b:e3',11,-74,'open',3),
 ('sala-reuniones','0e:3a:55:c1:20:9f',1,-76,'wpa2',6), ('impresora_3F','12:9e:04:7b:33:c8',6,-78,'otro',4),
 ('bodega','26:d0:18:aa:5e:71',13,-79,'wpa2',7), ('vecino','1a:44:b9:02:e7:0d',9,-81,'wpa3',5),
 ('red_de_prueba','02:00:5e:00:53:01',2,-83,'wpa2',8), (None,'36:81:2c:9d:40:b5',11,-85,'wpa2',9),
 ('kiosko','0a:7c:e1:66:19:24',5,-87,'open',11), ('estación-meteo','22:5b:03:f8:a1:6e',10,-89,'wpa2',12),
 ('mesh-04','2e:90:47:1c:cd:58',7,-92,'wpa2',15)]
EXTRA_CANALES = [1, 6, 6, 11]  # 4 redes más abajo en la lista (23 en total)
BLE = [('', 'c2:ff:ee:00:11:22', -52, 1), ('reloj-A7', 'd2:41:9a:0c:77:e1', -58, 1), ('audífonos', 'e6:13:b8:52:0a:9d', -61, 1),
 ('', 'f2:70:2d:c4:18:3b', -64, 2), ('sensor-temp', 'c6:5a:01:9e:b3:47', -66, 1), ('Teclado BT', 'da:08:6f:31:c2:90', -67, 1),
 ('', 'ce:93:24:e8:5b:06', -69, 3), ('parlante', 'e2:1d:c7:40:9a:6c', -71, 2), ('tag-llaves', 'f6:b4:58:13:0e:d7', -73, 1),
 ('', 'c2:0f:a6:7d:31:e8', -75, 4), ('pulsera', 'de:62:13:9b:a0:45', -76, 2), ('sensor-puerta', 'ea:39:d4:06:7c:12', -78, 1),
 ('', 'd6:c8:51:2e:94:3a', -80, 5), ('TV-living', 'fa:24:9e:b7:03:5d', -81, 3), ('', 'ca:7b:30:e5:16:a9', -83, 6),
 ('bici-luz', 'e6:05:6a:d1:c9:72', -85, 2), ('', 'd2:9c:f3:28:4b:e7', -86, 8), ('termo-04', 'ee:51:07:96:2a:3f', -88, 4),
 ('', 'fa:e3:6d:41:b0:18', -90, 9), ('mouse', 'ce:2a:95:7f:e8:04', -92, 3), ('', 'de:46:b1:0a:73:cd', -95, 12)]

def radar():
    s = S(); barra(s, ['1', '2', '3'], '3')
    # ventana de Radar: hueco de 4 px y borde de foco de 3 px
    s.rect(5.5, 35.5, 1269, 759, stroke=P['cobre'], sw=3)
    X0, X1 = 7, 1273
    # cabecera: estado de la radio
    s.rect(X0, 37, X1-X0, 44, P['fondo2'])
    s.rect(19, 47, 11*CH+16, 26, P['crisocola']); s.text(27, 65, 'conectada', P['fondo'], 500)
    x = 19 + 11*CH + 16 + 16
    s.text(x, 65, 'esp32c6 · deck-radio 0.1.0', P['texto2']); x += 27*CH + 16
    s.text(x, 65, 'escaneo', P['texto2']); s.text(x+8*CH, 65, 'ambos', P['texto']); x += 14*CH + 16
    s.text(x, 65, 'canal', P['texto2']); s.text(x+6*CH, 65, 'todos', P['texto']); x += 12*CH + 16
    s.text(x, 65, 'activa', P['texto2']); s.text(x+7*CH, 65, '3 min', P['texto']); x += 13*CH + 16
    casillero(s, x, 65, 'vbat')
    s.text(1261, 65, '61 fps', P['texto2'], 400, 'end')
    fin = 1261 - 6*CH - 24
    s.text(fin, 65, '0', P['texto'], 400, 'end'); s.text(fin - 2*CH, 65, 'descartadas', P['texto2'], 400, 'end')
    s.line(X0, 81.5, X1, 81.5, P['linea'])
    # ---- panel wifi (con foco) ----
    WX0, WX1 = X0, 762
    s.rect(WX0, 82, WX1-WX0, 36, P['fondo2']); s.rect(WX0, 82, WX1-WX0, 2, P['cobre'])
    s.text(19, 106, 'wifi', P['texto'], 500); s.text(19+5*CH, 106, '23 redes', P['texto2'])
    s.text(19+15*CH, 106, 'orden: señal', P['texto2'])
    s.rect(WX1-12-22*CH-10, 89, 22*CH+10, 24, P['fondo'], P['linea']); s.text(WX1-12-22*CH-5, 106, '/ filtrar', P['texto2'])
    # regla de canales 1–14 con cuántas redes hay en cada uno
    cuenta = {c: 0 for c in range(1, 15)}
    for r in WIFI: cuenta[r[2]] += 1
    for c in EXTRA_CANALES: cuenta[c] += 1
    base, paso, rx = 150, 50, 50
    s.line(rx-14, base+0.5, rx+13*paso+14, base+0.5, P['linea'])
    for c in range(1, 15):
        cx = rx + (c-1)*paso
        s.line(cx, base, cx, base+5, P['linea'])
        if cuenta[c]: s.rect(cx-8, base-4*cuenta[c]-2, 16, 4*cuenta[c], P['texto2'])
        s.text(cx, base+22, str(c), P['texto2'], 400, 'middle')
    # columnas
    cy = 198
    for xx, t, a in [(19, 'señal', 'start'), (124, 'red', 'start'), (334, 'bssid', 'start'), (522, 'ch', 'end'),
                     (540, 'seguridad', 'start'), (748, 'visto', 'end')]:
        s.text(xx, cy, t, P['texto2'], 400, a)
    s.line(WX0, cy+8.5, WX1, cy+8.5, P['linea'])
    y = cy + 8
    for i, (ssid, bssid, ch, rssi, auth, visto) in enumerate(WIFI):
        top = y + i*28; base_t = top + 20
        elegido = (i == 3)
        if elegido:
            s.rect(WX0, top, WX1-WX0, 28, P['fondo3']); s.rect(WX0, top, 3, 28, P['cobre'])
        senal(s, 19, base_t, rssi, elegido)
        if ssid is None: s.text(124, base_t, '(oculta)', P['texto2'])
        elif ssid.startswith('hex:'): s.text(124, base_t, ssid, P['texto2'])
        else: s.text(124, base_t, ssid if len(ssid) <= 20 else ssid[:19]+'…', P['texto'])
        s.text(334, base_t, bssid, P['texto2'])
        s.text(522, base_t, str(ch), P['texto'], 400, 'end')
        col = {'open': P['achiote'], 'wep': P['cochinilla']}.get(auth, P['texto2'])
        s.text(540, base_t, auth, col, 500 if auth in ('open', 'wep') else 400)
        s.text(748, base_t, f'{visto} s', P['texto2'], 400, 'end')
    # divisor entre paneles
    s.line(WX1+0.5, 82, WX1+0.5, 757, P['linea'])
    # ---- panel ble ----
    BX0 = WX1 + 1
    s.rect(BX0, 82, X1-BX0, 36, P['fondo2'])
    s.text(BX0+12, 106, 'ble', P['texto'], 500); s.text(BX0+12+4*CH, 106, '41 equipos', P['texto2'])
    s.rect(X1-12-18*CH-10, 89, 18*CH+10, 24, P['fondo'], P['linea']); s.text(X1-12-18*CH-5, 106, '/ filtrar', P['texto2'])
    cy = 146
    for xx, t, a in [(BX0+12, 'señal', 'start'), (BX0+118, 'nombre', 'start'), (BX0+272, 'mac', 'start'), (1261, 'visto', 'end')]:
        s.text(xx, cy, t, P['texto2'], 400, a)
    s.line(BX0, cy+8.5, X1, cy+8.5, P['linea'])
    y = cy + 8
    for i, (nombre, mac, rssi, visto) in enumerate(BLE):
        top = y + i*28; base_t = top + 20
        if top + 28 > 757: break
        senal(s, BX0+12, base_t, rssi)
        s.text(BX0+118, base_t, nombre or '(sin nombre)', P['texto'] if nombre else P['texto2'])
        s.text(BX0+272, base_t, mac, P['texto2'])
        s.text(1261, base_t, f'{visto} s', P['texto2'], 400, 'end')
    # pie: teclas
    s.rect(X0, 757, X1-X0, 36, P['fondo2']); s.line(X0, 757.5, X1, 757.5, P['linea'])
    x = 19
    for k, t in [('s', 'ordenar'), ('/', 'filtrar'), ('c', 'canal'), ('Tab', 'wifi/ble'), ('Esc', 'limpiar'), ('F12', 'fps')]:
        w = len(k)*CH + 12
        s.rect(x+0.5, 765.5, w, 21, P['fondo'], P['linea']); s.text(x+6.5, 781, k, P['texto'])
        s.text(x+w+8, 781, t, P['texto2']); x += w + 8 + len(t)*CH + 24
    s.text(1261, 781, 'Super+? atajos', P['texto2'], 400, 'end')
    return s.svg('Maqueta de Radar a 1280×800, tema noche')

def escritorio():
    s = S(); barra(s, ['1', '2'], '1')
    A = ANSI['noche']
    # dos foot lado a lado: el izquierdo con foco
    s.rect(5.5, 35.5, 631, 759, P['fondo'], P['cobre'], 3)
    s.rect(643.5, 35.5, 631, 759, P['fondo'], P['linea'], 3)
    def lineas(x0, filas):
        y = 62
        for fila in filas:
            x = x0
            for t, c in fila:
                s.text(x, y, t, c); x += len(t)*CH
            y += 20
    pr = lambda dirr: [('user@deck', A[6]), (':', P['texto']), (dirr, A[4]), ('$ ', P['texto'])]
    lineas(15, [
        pr('~') + [('uname -r', P['texto'])],
        [('7.3.0-cyberdeck', P['texto'])],
        pr('~') + [('ls /dev/serial/by-id/', P['texto'])],
        [('usb-Espressif_USB_JTAG_serial_debug_unit-if00', A[4])],
        pr('~') + [('free -m', P['texto'])],
        [('         total   used   free', P['texto'])],
        [('Mem:       987    286    514', P['texto'])],
        [('Swap:      493      0    493', P['texto'])],
        pr('~') + [('git status -s', P['texto'])],
        [(' M ', A[1]), ('docs/DISENO-VISUAL.md', P['texto'])],
        [('?? ', A[1]), ('docs/img/', P['texto'])],
        pr('~') + [('# ANSI 0–15:', A[8])],
    ])
    for i, c in enumerate(A):  # muestra de los 16 colores de la terminal
        s.rect(15 + i*36, 290, 30, 20, c)
    lineas(15, [[]]*13 + [pr('~')])
    s.rect(15 + 13*CH, 62 + 13*20 - 15, CH, 20, P['texto'])  # cursor de bloque
    lineas(653, [
        [('[  12.402] ', A[8]), ('usb 1-1: new full-speed USB device', P['texto'])],
        [('[  12.611] ', A[8]), ('cdc_acm 1-1:1.0: ttyACM0: USB ACM', P['texto'])],
        [('[  14.020] ', A[8]), ('usb 1-2: new low-speed USB device', P['texto'])],
        [('[  14.233] ', A[8]), ('input: USB Keyboard', P['texto'])],
        [('[  15.870] ', A[8]), ('lima 13040000.gpu: mod rev 0x0101', P['texto'])],
        [('[  21.004] ', A[8]), ('ttyACM0: usb_serial_generic_read', P['texto'])],
        [('[  21.006] ', A[8]), ('error -71', A[1])],
    ])
    # lanzador (fuzzel): anclado arriba, 40 caracteres de ancho
    fw = 40*CH + 2*16; fx = 640 - fw/2; fy = 38; fh = 12 + 28 + 8 + 8*28 + 12  # prompt y 8 filas (lines=8)
    s.rect(fx+1, fy+1, fw-2, fh-2, P['fondo2'], P['cobre'], 2)
    s.text(fx+16, fy+12+18, '/ ', P['cobre']); s.text(fx+16+2*CH, fy+12+18, 'ra', P['texto'])
    s.rect(fx+16+4*CH, fy+12+3, 2, 20, P['texto'])
    items = [('Radar', [0, 1]), ('Terminal (foot)', [2, 6]), ('Grabar pantalla', [1, 2])]
    for i, (nombre, marcas) in enumerate(items):
        ty = fy + 12 + 28 + 8 + i*28
        if i == 0: s.rect(fx+8, ty, fw-16, 28, P['cobre'])
        x = fx + 16
        for j, ch in enumerate(nombre):
            col = P['fondo'] if i == 0 else (P['cobre'] if j in marcas else P['texto'])
            s.text(x, ty+20, ch, col, 500 if (i == 0) else 400); x += CH
    # aviso (mako): arriba a la derecha, bajo la barra
    mw, mx, my = 360, 1280 - 8 - 360, 30 + 8
    s.rect(mx+1, my+1, mw-2, 86, P['fondo2'], P['cobre'], 2)
    s.text(mx+12, my+12+16, 'deck-status', P['texto2'])
    s.text(mx+12, my+12+38, 'Radio conectada', P['texto'], 700)
    s.text(mx+12, my+12+60, 'C6 en /dev/ttyACM0', P['texto'])
    return s.svg('Maqueta del escritorio a 1280×800: barra, dos foot, lanzador y aviso, tema noche')

img = os.path.join(REPO, 'docs', 'img'); os.makedirs(img, exist_ok=True)
open(os.path.join(img, 'radar-maqueta.svg'), 'w').write(radar())
open(os.path.join(img, 'escritorio-maqueta.svg'), 'w').write(escritorio())

md = open(PLANTILLA).read()
rell = {'PALETA': tabla_paleta(), 'CONTRASTE': tabla_contraste(),
        'BARRA_D': f'{BARRA_D:.0f}', 'BARRA_W': f'{BARRA_W:.0f}', 'BARRA_HUECO': f'{HUECO_HORA:.0f}',
        'ETIQUETA_PX': ', '.join(f'`{et}` {px}' for et, px in ETIQUETA_PX.items())}
for tema in T:
    for k, f in [('SWAY', bloque_sway), ('FOOT', bloque_foot), ('FUZZEL', bloque_fuzzel), ('MAKO', bloque_mako)]:
        rell[f'{k}_{tema.upper()}'] = f(tema)
def sub(m):
    assert m.group(1) in rell, m.group(1)
    return rell[m.group(1)]
md = re.sub(r'\{\{(\w+)\}\}', sub, md)
assert '{{' not in md
assert f'"min_width":{ETIQUETA_PX["bat"]},' in md  # el ejemplo JSON de §5.1 calza con el cálculo
open(os.path.join(REPO, 'docs', 'DISENO-VISUAL.md'), 'w').write(md)

# deriva: todo hex en el .md y en los SVG tiene que estar en la paleta validada
validos = {'#285577'} | {c.upper() for p in T.values() for c in p.values()} | {c.upper() for l in ANSI.values() for c in l}
for f in ['docs/DISENO-VISUAL.md', 'docs/img/radar-maqueta.svg', 'docs/img/escritorio-maqueta.svg']:
    txt = open(os.path.join(REPO, f)).read()
    for m in re.finditer(r'(?<![0-9A-Za-z_:])#?([0-9A-Fa-f]{6})(?:ff)?(?![0-9A-Za-z_:])', txt):
        if m.group(0).startswith('#') or re.search(r'=\s*$|\s$', txt[max(0, m.start()-12):m.start()]):
            h = '#' + m.group(1).upper()
            if h not in validos: fallas.append(f'{f}: color fuera de paleta {m.group(0)}')
print('FALLAS:', fallas if fallas else 0)
sys.exit(1 if fallas else 0)
