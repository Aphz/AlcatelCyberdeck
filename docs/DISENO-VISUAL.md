# Diseño visual del Cyberdeck

Identidad visual del deck: paleta, tipografía, formas, distribución de la barra, el lanzador, los avisos y Radar, y los valores listos para copiar en sway, foot, fuzzel y mako. Responde a la tarea 3 del plan y al principio 8 de [`ENTORNO-GRAFICO.md`](ENTORNO-GRAFICO.md) (§4).

La pantalla es de 10", 1280×800 en horizontal y 149 ppi. El deck se usa en terreno, de noche y a pleno sol, con el teclado físico.

## 1. La idea: libreta de terreno

El deck es una tablet de descarte que se convierte en instrumento de medición. La identidad sale de eso. Toma prestadas dos cosas del trabajo de campo en Latinoamérica:

- **La libreta de terreno** del topógrafo o del geólogo: papel crudo, tinta oscura, casilleros que se llenan a mano, reglas graduadas. De ahí salen el fondo cálido, la letra de máquina y las formas: reglas, casilleros y placas.
- **Los pigmentos y minerales de la región**, que dan nombre y tono a los colores de estado: el **cobre** y su mineral, la **crisocola**; la grana **cochinilla**, el **achiote** y el **añil**. Cada color tiene un trabajo fijo (§2) y nunca va solo: siempre lo acompaña una palabra.

La letra es **Fira Mono**. Fira se dibujó para Firefox OS, un sistema para teléfonos baratos que se lanzó en 2013 en muchos países de Latinoamérica, con equipos como el Alcatel OneTouch Fire, y que después se abandonó. Es la letra de un sistema descartado puesta en un Alcatel descartado.

### Lo que no es

| Referencia | Cómo se ve | Qué hace distinto el deck |
|---|---|---|
| Cheip OS | Tarjetas muy redondeadas (radios de 18 a 28 px en su código), negro y blanco puros, efecto vidrio, roles de color tipo Material | Todo recto, opaco y cálido; letra monoespaciada; sin tarjetas |
| sway e i3 por defecto | Azul `#285577` para el foco, barras de título con texto, barra negra con letra blanca | Sin barras de título, borde de foco cobre, barra café con etiquetas en minúscula |
| «Hacker» verde sobre negro | Verde fósforo, letra que cae, negro puro | Sin verde fósforo. El verde azulado es la crisocola: marca «conectada», el lado donde se abre la próxima ventana (indicador de sway) y es el cian de la terminal (ANSI 6, y uno más claro en ANSI 14). El verde de la terminal (ANSI 2) es un verde hoja apagado. El fondo es tinta de nogal, no negro |
| Cyberpunk de neón | Morado y cian que brillan, degradados, resplandor | Sin brillo, sin degradados ni transparencias; pigmentos mate |

La temperatura (café oscuro, crema, ocre) recuerda de lejos a Gruvbox, un tema común en sway. Lo que diferencia al deck no es el color sino las formas de §4: la placa, el lomo, la regla, el casillero y la tecla.

## 2. Paleta

Hay dos temas con los mismos nombres de color:

- **Noche** (el predeterminado): fondo oscuro y cálido. Molesta poco a la vista en la oscuridad y se lee con el brillo bajo (`Super+F5`).
- **Sol**: fondo de papel y tinta casi negra. Con sol directo, la pantalla transmisiva refleja la luz y un fondo claro se lee mejor que uno oscuro. Los colores son más oscuros para que el contraste no baje del mínimo.

| Token | Noche | Sol | Uso |
|---|---|---|---|
| `fondo` | `#17130F` | `#F4EDDE` | fondo general, terminal, listas de Radar |
| `fondo-2` | `#221C16` | `#E8DFCC` | barra, avisos, lanzador, cabeceras de Radar |
| `fondo-3` | `#2F271F` | `#DACDB4` | fila elegida, escritorio y pestaña activos sin foco |
| `línea` | `#7A6856` | `#887760` | bordes sin foco, divisores, marcos (no se usa para texto) |
| `texto` | `#EDE4D3` | `#18130E` | texto principal |
| `texto-2` | `#B4A68F` | `#4D4134` | etiquetas y datos secundarios |
| `cobre` | `#DB8C52` | `#84400F` | acento: foco, selección, placas, prompt |
| `achiote` | `#E6B547` | `#6E5200` | aviso y dato desconocido `?` |
| `cochinilla` | `#F2737F` | `#A1213A` | error, desconectado, urgente |
| `crisocola` | `#63C7B2` | `#145F54` | bien, conectado |
| `añil` | `#93A6EC` | `#34479A` | azul de la terminal (ANSI 4) y enlaces |

Reglas:

1. **El color nunca va solo.** Cada estado se escribe además con palabras («conectada», «open», `?`), para leerlo con reflejos o con daltonismo.
2. **`línea` no se usa para texto.** Solo para bordes y divisores (≥ 3:1).
3. **Sin transparencias, degradados ni sombras.** Si lima falla, sway dibuja con la CPU (pixman, D2) y cada mezcla cuesta cuadros por segundo. Además, al sol una sombra no se ve y un degradado se lava.

### 2.1 Contraste

Razón de contraste WCAG 2.x (luminancia relativa), calculada con `python3 -I` sobre los valores de arriba, no estimada. Mínimo: 4,5:1 para todo texto; 3:1 para bordes que separan cosas. Todos los pares cumplen.

**Noche** — texto (filas) sobre fondo (columnas):

| | fondo | fondo-2 | fondo-3 |
|---|---|---|---|
| texto | 14,6 | 13,4 | 11,6 |
| texto-2 | 7,7 | 7,1 | 6,1 |
| cobre | 6,9 | 6,3 | 5,5 |
| achiote | 9,7 | 8,9 | 7,7 |
| cochinilla | 6,6 | 6,0 | 5,3 |
| crisocola | 9,1 | 8,3 | 7,2 |
| añil | 7,8 | 7,1 | 6,2 |

| Placa: texto `fondo` sobre… | Razón | Dónde |
|---|---|---|
| cobre | 6,9 | foco de ventana y pestaña, escritorio actual, selección del lanzador y de foot |
| crisocola | 9,1 | radio «conectada» |
| achiote | 9,7 | radio «sin respuesta», modo de atajos de sway |
| cochinilla | 6,6 | radio «desconectada» o «versión no soportada», ventana y escritorio urgentes |

| Sin texto (mínimo 3:1) | Razón | Dónde |
|---|---|---|
| línea sobre fondo | 3,5 | borde de ventana sin foco, divisores, marco de teclas |
| línea sobre fondo-2 | 3,2 | divisores dentro de paneles |
| cobre sobre fondo | 6,9 | borde de la ventana con foco, lomo de la fila elegida |
| achiote sobre fondo-2 | 8,9 | marco del casillero `?` |

ANSI 1–15 como texto sobre `fondo`: 1: 6,6 · 2: 9,3 · 3: 9,7 · 4: 7,8 · 5: 8,3 · 6: 9,1 · 7: 7,7 · 8: 6,1 · 9: 9,3 · 10: 12,1 · 11: 12,6 · 12: 10,9 · 13: 11,6 · 14: 12,0 · 15: 14,6

ANSI 0 como texto sobre ANSI 1–7 de fondo (barra de tmux, htop): 1: 5,3 · 2: 7,4 · 3: 7,7 · 4: 6,2 · 5: 6,6 · 6: 7,2 · 7: 6,1

**Sol** — texto (filas) sobre fondo (columnas):

| | fondo | fondo-2 | fondo-3 |
|---|---|---|---|
| texto | 15,8 | 13,9 | 11,7 |
| texto-2 | 8,5 | 7,5 | 6,3 |
| cobre | 6,6 | 5,8 | 4,9 |
| achiote | 6,3 | 5,5 | 4,7 |
| cochinilla | 6,4 | 5,7 | 4,8 |
| crisocola | 6,4 | 5,7 | 4,8 |
| añil | 7,2 | 6,3 | 5,3 |

| Placa: texto `fondo` sobre… | Razón | Dónde |
|---|---|---|
| cobre | 6,6 | foco de ventana y pestaña, escritorio actual, selección del lanzador y de foot |
| crisocola | 6,4 | radio «conectada» |
| achiote | 6,3 | radio «sin respuesta», modo de atajos de sway |
| cochinilla | 6,4 | radio «desconectada» o «versión no soportada», ventana y escritorio urgentes |

| Sin texto (mínimo 3:1) | Razón | Dónde |
|---|---|---|
| línea sobre fondo | 3,7 | borde de ventana sin foco, divisores, marco de teclas |
| línea sobre fondo-2 | 3,3 | divisores dentro de paneles |
| cobre sobre fondo | 6,6 | borde de la ventana con foco, lomo de la fila elegida |
| achiote sobre fondo-2 | 5,5 | marco del casillero `?` |

ANSI 1–15 como texto sobre `fondo`: 1: 6,4 · 2: 5,4 · 3: 6,3 · 4: 7,2 · 5: 6,5 · 6: 6,4 · 7: 8,5 · 8: 6,6 · 9: 4,8 · 10: 4,7 · 11: 5,1 · 12: 5,5 · 13: 5,0 · 14: 4,8 · 15: 12,8

ANSI 0 como texto sobre ANSI 1–7 de fondo (barra de tmux, htop): 1: 6,4 · 2: 5,4 · 3: 6,3 · 4: 7,2 · 5: 6,5 · 6: 6,4 · 7: 8,5


El ANSI 0 («negro») es el tono de fondo de cada tema, no un color de texto: así el texto negro sobre un color (la barra de tmux, que por defecto es negra sobre verde, o las barras de htop) se lee en los dos temas. Por eso `\e[30m` sobre el fondo por defecto no se ve, como pasa en casi todos los temas. Los colores 1 a 15 están pensados como texto sobre `fondo`. Usados como fondo con otro texto encima (`\e[4Xm`), el contraste no se garantiza.

## 3. Tipografía

**Fira Mono**, paquete de Alpine **`font-fira-mono-otf`** (paquete 4.301-r1 en Alpine edge, 382 KB instalado; es lo que tiene que agregar `deck-ui` a sus dependencias). Trae tres pesos: Regular (400), Medium (500) y Bold (700). El nombre para fontconfig es `Fira Mono`.

Por qué esta y no otra:

- Es monoespaciada y tabular: las columnas de BSSID, MAC, canal y dBm quedan alineadas sin trucos.
- Cubre el español completo (ñ, tildes, ¿, ¡) y los signos que usa la interfaz (`·`, `…`, `−`).
- Pesa casi nada. Las alternativas que se miraron en el índice de Alpine: Iosevka (`font-iosevka-base`, 512 MB instalado: descartada por peso); JetBrains Mono (bien hecha, pero es la cara de las herramientas de programación de escritorio); DejaVu Sans Mono (es la letra de respaldo de todo Linux, o sea, el aspecto genérico); Terminus (es de mapa de bits y solo sirve para la consola); IBM Plex Mono (en Alpine solo viene en su versión Nerd Font).

### Tamaños

Hay **un solo tamaño en toda la interfaz: 16 px**. La jerarquía se marca con el peso y el color, no con el tamaño. En una pantalla de 10" eso deja más filas de datos y evita títulos grandes que no aportan.

| Dónde | Letra | px (lógicos, escala 1) | pt en la config |
|---|---|---|---|
| Terminal (foot) | Fira Mono Regular | 16 | 12 |
| Barra (swaybar) | Fira Mono Regular (swaybar no cambia el peso, solo los colores) | 16 | 12 |
| Lanzador (fuzzel) | Fira Mono Regular | 16 | 12 |
| Avisos (mako) | Fira Mono; el resumen en Bold | 16 | 12 |
| Radar (Slint) | Fira Mono; encabezados y estados en Medium | 16 | (Slint usa px: `font-size: 16px`) |

Cómo se relacionan px y pt:

- Las herramientas convierten pt a px a **96 dpi lógicos**: 12 pt × 96 / 72 = **16 px**, con sway en escala 1. Esa es la equivalencia del principio 3 de la spec («16 px y foot en 12 pt»).
- En el vidrio, a 149 ppi, 16 px miden **2,7 mm** (unos 7,7 pt físicos). La altura de la x de Fira Mono es de 1,4 mm, parecida a la de un notebook de 13" a la misma distancia.
- **foot y fuzzel llevan `dpi-aware=no`.** Si no, fuzzel (que viene en `auto`) usaría los 149 ppi reales y 12 pt se verían como 24,8 px. foot ya viene en `no`, pero se fija igual para que no dependa de la versión.
- Si en la fase 2 no se lee bien a 50 cm, se sube **todo** a 13 pt (17,3 px), no solo una parte.

## 4. Formas, bordes y espaciado

**Esquinas rectas en todo** (radio 0): ventanas, barra, lanzador, avisos y Radar. Es lo que sway dibuja de por sí, y así todo calza.

| Grosor | Para qué |
|---|---|
| 1 px | Divisores, marco de las teclas, marco del casillero `?`, campo de filtro |
| 2 px | Borde del lanzador y de los avisos; raya de arriba del panel con foco en Radar |
| 3 px | Borde de ventana (cobre con foco, `línea` sin foco); lomo de la fila elegida |

**Espaciado** en pasos de 4 px: 4, 8, 12, 16 y 24. Filas de lista de 28 px. Barra de 30 px. Hueco entre ventanas: 4 px (`gaps inner 4`). Margen interior de paneles: 12 px. Margen de foot: 8 px.

**Las cinco formas propias** (la firma del deck):

1. **Placa:** lo activo es un rectángulo lleno de color con texto `fondo` encima. Por ejemplo, el escritorio actual, la pestaña con foco, la selección del lanzador o el estado de la radio.
2. **Lomo:** una raya cobre de 3 px a la izquierda de la fila elegida, como la pestaña de una libreta.
3. **Regla:** las escalas son reglas graduadas con marcas: la de canales del 1 al 14 y la de señal, de −100 a −30 dBm.
4. **Casillero:** un dato que no se midió es un `?` en achiote dentro de un marco de 1 px, como un casillero vacío del formulario.
5. **Tecla:** los atajos se dibujan como teclas: la letra dentro de un marco de 1 px, con la acción al lado en `texto-2`.

## 5. Distribución

### 5.1 Barra de estado

Va **arriba**, con 30 px de alto y fondo `fondo-2`. Arriba porque el borde de abajo queda junto a la bisagra de la concha, y lo más probable es que el labio del teclado lo tape en parte. Se confirma al montar la tablet en la carcasa.

| Zona | Qué muestra | Cómo se ve |
|---|---|---|
| Izquierda | Escritorios (`1`…`5`, solo los que tienen ventanas) y el modo de atajos si hay uno activo | Escritorio actual: placa cobre con el número en Regular. Los demás: número en `texto-2`. Urgente: placa cochinilla. Modo: placa achiote |
| Centro | Fecha y hora: `mié 09 dic 21:40`. Mientras abre algo pesado (principio 5), `21:40 · abriendo radar…` | `texto`. Si el año es anterior a 2026, la hora es un casillero `?` |
| Derecha | `radio`, `wifi`, `luz` y `bat`, en ese orden | Etiqueta en minúscula en `texto-2` y valor en `texto`. Radio conectada: el valor (`C6`, `CP210x`, `CH34x` o la cuenta, como `3 radios`) en crisocola. Sin radio: `radio 0` |

**Cómo se ve el `?`:** la etiqueta sigue en `texto-2` y el valor es un `?` en achiote dentro de un marco achiote de 1 px. Por ejemplo, `bat ?` con el elevador externo del deck, hasta tener el divisor en la ESP32 (R8). El `?` no es un error: es un casillero que falta llenar. Por eso va en achiote y no en cochinilla.

**Valores** que escribe `deck-status` (tarea 4): `radio` lleva los nombres cortos separados por espacio, o `0`. Si los nombres juntos pasan de 8 caracteres, que es el ancho del valor (`C6 CH34x`), lleva la cuenta: `2 radios`, `3 radios`; desde 10, `10 rad`. Así nunca se pasa del ancho fijo. `wifi` lleva el nombre de la interfaz (`wlan0`) o `no`. `luz` lleva el porcentaje o `?`. `bat` lleva `carga`, `descarga`, `llena` o `?`. Mientras la tablet use su batería propia, `bat` sale de `power_supply/*/status`; con el elevador externo del deck pasa a `?` hasta tener el divisor en la ESP32 (R8 de la spec).

swaybar no tiene una zona central: pone los escritorios a la izquierda y todo el estado a la derecha. Para que la hora quede al centro, `deck-status` usa el **protocolo JSON de swaybar** (i3bar) con anchos fijos:

- **Cada indicador son dos bloques:** la etiqueta (`"bat "`, con espacio al final, en `texto-2`) y el valor. La etiqueta lleva `"separator_block_width": 0` para quedar pegada al valor; el valor lleva `"separator_block_width": 16`. Todos llevan `"separator": false`: se separan con aire, no con rayas.
- **Ancho fijo por indicador**, para que la barra no salte cuando cambia un valor: 14, 10, 8 y 12 caracteres (`radio C6 CH34x` o `radio 3 radios`, `wifi wlan0`, `luz 100%`, `bat descarga`).
  - Con valor conocido, la etiqueta lleva `min_width` igual a su texto y el valor lleva `min_width` con el valor más largo (`"C6 CH34x"`, `"wlan0"`, `"100%"`, `"descarga"`), alineado a la izquierda.
  - Con `?`, el valor es `" ? "` con el marco y **sin** `min_width`, para que el marco abrace al `?`. swaybar le suma a un bloque con borde 1 px de borde y 3 px de margen por lado: el bloque mide 3 caracteres + 8 px (≈ 37 px). Lo que sobra pasa a la etiqueta, como número en px y con `"align": "right"`, así queda pegada al marco: `radio` 98, `wifi` 59, `luz` 40, `bat` 78. Con eso el indicador mide lo mismo con valor o con `?`, y la barra no salta.
- **La hora va primero**, con `"align": "center"` y `min_width` = `1280 − 2 × D` px. D es todo lo que queda a la derecha del bloque de la hora: `status_edge_padding` (12), cuatro `separator_block_width` de 16 (después de la hora, de `radio`, de `wifi` y de `luz`; el último bloque no lleva) y los 44 caracteres de los indicadores, a 9,6 px cada uno con Fira Mono a 16 px. Da D = 498 px y un `min_width` de **283 px** para la hora. Si cambia la letra o los bloques, se recalcula.
- **«abriendo…»** va en el mismo bloque de la hora: `21:40 · abriendo radar…` mide unos 221 px y cabe en los 283 px, así que la hora no se corre. Un nombre que no quepa se corta con `…` en 29 caracteres.
- **Si la hora es `?`**, el bloque es `" ? "` con el marco (≈ 37 px, ver arriba) y sin `min_width`, y su `separator_block_width` sube a 139 px, para que el centro del marco caiga en x = 640.

Un indicador con valor desconocido se ve así (`deck-status` lo copia tal cual):

```json
{"name":"bat","instance":"etiqueta","full_text":"bat ","color":"#B4A68F","min_width":78,"align":"right","separator":false,"separator_block_width":0},
{"name":"bat","instance":"valor","full_text":" ? ","color":"#E6B547","border":"#E6B547","border_top":1,"border_bottom":1,"border_left":1,"border_right":1,"separator":false}
```

`bat` es el último bloque: no lleva `separator_block_width`, porque swaybar lo ignora en el borde. Un `?` en otro indicador (por ejemplo `luz`) sí lleva `"separator_block_width":16`.

Y uno con valor conocido:

```json
{"name":"radio","instance":"etiqueta","full_text":"radio ","color":"#B4A68F","min_width":"radio ","separator":false,"separator_block_width":0},
{"name":"radio","instance":"valor","full_text":"C6","color":"#63C7B2","min_width":"C6 CH34x","align":"left","separator":false,"separator_block_width":16}
```

Los colores van en el tema noche; en sol se usan los de la columna «Sol». Si `deck-status` escribe texto plano en vez de JSON, la barra igual funciona, pero todo sale en `texto`, sin marcos y con la hora a la derecha.

### 5.2 Lanzador (fuzzel)

- Cae **desde la barra, centrado arriba**, como una ficha: 40 caracteres de ancho y 8 filas, con un borde cobre de 2 px.
- El prompt es **`/ `**, la misma tecla que filtra en Radar: en el deck, `/` siempre es «buscar».
- Las letras que coinciden van en cobre. La fila elegida es una placa cobre con texto `fondo`.
- Sin iconos: ahorra memoria y el deck habla con palabras.
- El menú de energía (`deck-energia`, fuzzel en modo dmenu) usa el mismo aspecto.

### 5.3 Avisos (mako)

- Aparecen **arriba a la derecha, bajo la barra**, justo debajo de los indicadores de radio y batería, que son los que más avisos generan. Tienen 360 px de ancho y se ven 3 a la vez como máximo.
- Cada aviso tiene tres líneas: quién lo manda (en `texto-2`), el resumen (en Bold) y el detalle.
- La urgencia se ve en el borde y en el tiempo:
  - baja: borde `línea`, dura 4 s;
  - normal: borde cobre, dura 6 s;
  - crítica: borde cochinilla y no se va sola.

### 5.4 Radar

![Maqueta de Radar](img/radar-maqueta.svg)

Radar ocupa toda la pantalla bajo la barra (`Super+R`, y `Super+F` si hay otra ventana). De arriba hacia abajo:

**1. Estado de la radio** (franja de 44 px en `fondo-2`). A la izquierda va una **placa** con el estado, en un color aparte, como pide E1:

| Estado | Cuándo (según el protocolo) | Placa |
|---|---|---|
| `conectada` | Llegan líneas y `hola.v` es 1 | crisocola |
| `sin respuesta` | Pasan más de 10 s sin ninguna línea | achiote |
| `desconectada` | El puerto desapareció; se reintenta cada 2 s | cochinilla |
| `versión no soportada` | `hola.v` es distinto de 1 | cochinilla |

Después de la placa vienen, en `texto-2` con el valor en `texto`: el chip y el firmware (de `hola`), el modo de `escaneo`, el `canal` (`todos` si es 0) y el tiempo `activa` (de `uptime`). `vbat` muestra el casillero `?` mientras `vbat_mv` sea `null`.

A la derecha van las `descartadas` (líneas que no se entendieron; si son más de 0, el número va en achiote) y el contador de **fps**, en `texto-2`. El contador se muestra y se oculta con `F12`, y parte oculto.

**2. Dos paneles lado a lado:** Wi-Fi a la izquierda (755 px) y BLE a la derecha (510 px). Así se ve todo de un vistazo, sin cambiar de modo. `Tab` pasa el foco de un panel al otro. El panel con foco lleva una raya cobre de 2 px arriba, y su cabecera muestra el total (`23 redes`), el orden actual (`orden: señal`) y el campo de filtro.

- **Regla de canales** (solo Wi-Fi): las marcas del 1 al 14, con una barrita sobre cada canal que muestra cuántas redes hay en él. Así se ve de un golpe qué canal está lleno.
  - `c` pide un número del 0 al 14 y Enter. Radar manda `{"c":"canal","n":…}`.
  - El canal fijo se marca con una placa cobre sobre su número, y la cabecera dice `canal 6`. El 0 vuelve a `todos`.
- **Columnas Wi-Fi:**
  - `señal`: una regla de 48 px (−100 a −30 dBm, relleno cobre) y el valor en dBm;
  - `red`;
  - `bssid`;
  - `ch`;
  - `seguridad`;
  - `visto`: segundos desde la última línea de esa red, medidos en el deck.
- **Columnas BLE:** `señal`, `nombre`, `mac` y `visto`.
- **Casos especiales:**
  - SSID oculto: `(oculta)` en `texto-2`.
  - SSID que no es UTF-8: `hex:` y el valor de `ssid_hex`, en `texto-2`.
  - BLE sin nombre: `(sin nombre)` en `texto-2`.
  - SSID de más de 20 caracteres: se corta con `…`.
- **`seguridad`** muestra el valor tal cual lo manda el protocolo (`open`, `wep`, `wpa`, `wpa2`, `wpa3`, `wpa2-ent` u `otro`), porque es una auditoría. `open` va en achiote y `wep` en cochinilla, los dos en Medium; el resto, en `texto-2`.
- **Fila elegida:** fondo `fondo-3` con el **lomo** cobre. Se mueve con las flechas o tocándola.
- **`s`** ordena por señal. Si se aprieta de nuevo, vuelve al orden de llegada. La cabecera dice cuál está activo.
- **`/`** convierte el campo de filtro del panel con foco en una entrada con borde cobre: `/ casa` y al lado `4 de 23`. Filtra por `red` y `bssid` en Wi-Fi, y por `nombre` y `mac` en BLE. `Esc` lo limpia.
- **Si la radio se desconecta**, la lista no se borra. Se queda con lo último que se vio, todo en `texto-2`, y la columna `visto` sigue contando. Así se nota que el dato envejece y no se inventa nada.

**3. Pie con las teclas** (36 px en `fondo-2`): `s` ordenar, `/` filtrar, `c` canal, `Tab` wifi/ble, `Esc` limpiar, `F12` fps, y a la derecha `Super+?` atajos. Cada tecla va dibujada como tecla.

Los colores y tamaños de Radar salen de la misma tabla de §2: en Slint se declaran como un `global Tema` con los once tokens, para que noche y sol se cambien en un solo lugar.

### 5.5 Escritorio

![Maqueta del escritorio](img/escritorio-maqueta.svg)

La maqueta muestra la barra, dos `foot` lado a lado (el de la izquierda con foco, con borde cobre; el de la derecha con borde `línea`), los 16 colores ANSI, el lanzador abierto con `/ ra` y un aviso normal arriba a la derecha.

## 6. Valores para copiar

Noche es el tema predeterminado. Para pasar a sol, se cambian los bloques de color por los de sol y se recarga: `swaymsg reload` (sway y barra) y `makoctl reload` (avisos). foot y fuzzel toman el cambio la próxima vez que se abren. Un atajo para alternar los temas no está en §4.1; si se quiere, se agrega en `deck-ui`.

### sway y swaybar

```
# pmos/deck-ui/colores.conf (/etc/sway/deck/config.d/colores.conf) — tema noche
default_border pixel 3
default_floating_border pixel 3
gaps inner 4
font pango:Fira Mono 12
titlebar_padding 8 4
output * bg #17130F solid_color

# clase                 borde   fondo   texto   indicador hijo
client.focused          #DB8C52 #DB8C52 #17130F #63C7B2 #DB8C52
client.focused_inactive #2F271F #2F271F #EDE4D3 #2F271F #7A6856
client.unfocused        #221C16 #221C16 #B4A68F #221C16 #7A6856
client.urgent           #F2737F #F2737F #17130F #F2737F #F2737F
client.placeholder      #17130F #17130F #EDE4D3 #17130F #17130F

bar {
    position top
    height 30
    font pango:Fira Mono 12
    status_command deck-status
    workspace_min_width 36
    status_edge_padding 12
    colors {
        background #221C16
        statusline #EDE4D3
        separator  #7A6856
        #                  borde   fondo   texto
        focused_workspace  #DB8C52 #DB8C52 #17130F
        active_workspace   #2F271F #2F271F #EDE4D3
        inactive_workspace #221C16 #221C16 #B4A68F
        urgent_workspace   #F2737F #F2737F #17130F
        binding_mode       #E6B547 #E6B547 #17130F
    }
}
```

```
# pmos/deck-ui/colores.conf (/etc/sway/deck/config.d/colores.conf) — tema sol
default_border pixel 3
default_floating_border pixel 3
gaps inner 4
font pango:Fira Mono 12
titlebar_padding 8 4
output * bg #F4EDDE solid_color

# clase                 borde   fondo   texto   indicador hijo
client.focused          #84400F #84400F #F4EDDE #145F54 #84400F
client.focused_inactive #DACDB4 #DACDB4 #18130E #DACDB4 #887760
client.unfocused        #E8DFCC #E8DFCC #4D4134 #E8DFCC #887760
client.urgent           #A1213A #A1213A #F4EDDE #A1213A #A1213A
client.placeholder      #F4EDDE #F4EDDE #18130E #F4EDDE #F4EDDE

bar {
    position top
    height 30
    font pango:Fira Mono 12
    status_command deck-status
    workspace_min_width 36
    status_edge_padding 12
    colors {
        background #E8DFCC
        statusline #18130E
        separator  #887760
        #                  borde   fondo   texto
        focused_workspace  #84400F #84400F #F4EDDE
        active_workspace   #DACDB4 #DACDB4 #18130E
        inactive_workspace #E8DFCC #E8DFCC #4D4134
        urgent_workspace   #A1213A #A1213A #F4EDDE
        binding_mode       #6E5200 #6E5200 #F4EDDE
    }
}
```

### foot

```ini
# pmos/deck-ui/foot.ini — tema noche
[main]
font=Fira Mono:size=12
dpi-aware=no
pad=8x8

[colors]
foreground=EDE4D3
background=17130F
regular0=2F271F
regular1=F2737F
regular2=9CC46E
regular3=E6B547
regular4=93A6EC
regular5=D99AD0
regular6=63C7B2
regular7=B4A68F
bright0=A0927D
bright1=F7A0A8
bright2=BEDB97
bright3=F2D27E
bright4=B8C6F5
bright5=EBC0E5
bright6=9ADDCF
bright7=EDE4D3
selection-foreground=17130F
selection-background=DB8C52
```

```ini
# pmos/deck-ui/foot.ini — tema sol
[colors]
foreground=18130E
background=F4EDDE
regular0=F4EDDE
regular1=A1213A
regular2=3D6B1E
regular3=6E5200
regular4=34479A
regular5=8A2E7E
regular6=145F54
regular7=4D4134
bright0=5E5142
bright1=B83A4E
bright2=46752A
bright3=7F5F00
bright4=4458B0
bright5=A03F93
bright6=1B7466
bright7=2E261D
selection-foreground=F4EDDE
selection-background=84400F
```

### fuzzel

fuzzel pide los colores como `RRGGBBAA`, sin `#`.

```ini
# pmos/deck-ui/fuzzel.ini — tema noche
[main]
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

[colors]
background=221C16ff
text=EDE4D3ff
prompt=DB8C52ff
input=EDE4D3ff
match=DB8C52ff
selection=DB8C52ff
selection-text=17130Fff
selection-match=17130Fff
border=DB8C52ff
```

```ini
# pmos/deck-ui/fuzzel.ini — tema sol
[colors]
background=E8DFCCff
text=18130Eff
prompt=84400Fff
input=18130Eff
match=84400Fff
selection=84400Fff
selection-text=F4EDDEff
selection-match=F4EDDEff
border=84400Fff
```

### mako

```ini
# pmos/deck-ui/mako.conf (/etc/deck/xdg/mako/config) — tema noche
font=Fira Mono 12
border-size=2
border-radius=0
padding=12
margin=8
width=360
anchor=top-right
default-timeout=6000
max-visible=3
markup=1
format=<span foreground="#B4A68F">%a</span>\n<b>%s</b>\n%b
background-color=#221C16
text-color=#EDE4D3
border-color=#DB8C52

[urgency=low]
border-color=#7A6856
default-timeout=4000

[urgency=critical]
border-color=#F2737F
default-timeout=0
```

```ini
# pmos/deck-ui/mako.conf (/etc/deck/xdg/mako/config) — tema sol
format=<span foreground="#4D4134">%a</span>\n<b>%s</b>\n%b
background-color=#E8DFCC
text-color=#18130E
border-color=#84400F

[urgency=low]
border-color=#887760
default-timeout=4000

[urgency=critical]
border-color=#A1213A
default-timeout=0
```

## 7. Pendiente de comprobar en la tablet (fase 2)

1. **Legibilidad a 50 cm**, de noche con el brillo bajo y al sol con el tema sol. Si falla, todo pasa a 13 pt (§3).
2. **foot 1.28** (la versión de Alpine edge): confirmar con `foot --check-config` que la sección se llama `[colors]`. Las versiones recientes tienen dos temas que se alternan en caliente, y quizá con otro nombre de sección.
3. **fuzzel 1.15:** confirmar que acepta `anchor=top`, `y-margin` y `dpi-aware=no` (`fuzzel --check-config`).
4. **Centro de la barra:** medir que la hora quede centrada con Fira Mono y ajustar el `min_width` de §5.1.
5. **Fira Mono en pantalla:** revisar que `0` y `O`, y `1`, `l` e `I`, se distingan bien en los SSID.
