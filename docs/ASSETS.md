# Assets originales

Cada imagen del juego tiene una ficha en la ROM del programa: ancho, alto, offset en la ROM de graficos (en bits) y control (bpp / formato con saltos).
Muchas pantallas son *trozos* (tiras o piezas con transparencia) que el juego junta al dibujar.

Exportar piezas de una pantalla (indexado, con la paleta original):
  run <romdir> <frames> out.ppm [entradas...] onlypal=19,1a export=<carpeta> exportfrom=<frame> png=compuesto.png
- `onlypal` filtra por bloque de paleta (los dos primeros digitos de `pal=` en la traza DMA).
- Cada PNG es indexado (256 colores); el indice 0 es transparente en las piezas con saltos.
- `manifest.txt` lista offset, tamano, bpp, comando DMA y bloque de paleta de cada pieza.
Siguiente paso previsto: herramienta de importacion (PNG editado -> parche de assets).

## Reglas de pantalla (`fills/*.txt`)
Ya **no hay parches de imagen por encima** (PNG de relleno): se eliminaron del programa. Quedan solo reglas de texto (`nodim.txt`, `whitefx.txt`, `edges.txt`), descritas abajo.
Los huecos de arte que antes cubrian esos PNG (marco del selector, pantalla de continue, historia de la intro) se completan ahora desde la propia imagen del juego, sin ficheros
(`Fills::apply_gaps`, ver `docs/PLAN.md`).

## No oscurecer en fatalities (`fills/nodim.txt`)
Durante un fatality el juego oscurece de golpe muchos bloques de paleta. Las lineas de `nodim.txt` protegen un bloque
concreto: `nombre BLOQUE indice=valor555 ...`. Solo se ignora una escritura que oscurece una entrada a menos del 55 %
de golpe, y solo si el bloque tiene ahora mismo la firma indicada (asi afecta a un unico escenario). Incluido: nubes y cielo de The Tower (bloque 04).

## Bordes de escenario (`fills/edges.txt`)
Algunas capas del escenario tienen un ancho finito: cuando la camara llega a su limite (peleadores pegados al borde de la pantalla)
queda una franja vacia (en The Pit II: 3 px a la izquierda y 9 px a la derecha en el suelo/baranda de piedra, 12 px a la derecha en la baranda gris frontal).
El parche completa esa franja **reflejando** las columnas vecinas de la misma capa (los adornos son simetricos respecto al corte).
Linea: `nombre firma | LADO:y0-y1:bloques_capa ... | fondo=lo-hi`
- `firma`: entradas de paleta `bloque:indice=valor555` que identifican el escenario (solo actua en ese escenario).
- `LADO:y0-y1:bloques`: `L` o `R`, filas y bloques de paleta de la capa. El ancho de la franja se detecta solo en cada fotograma (0 = camara no en el limite = no hace nada).
- `fondo=lo-hi`: bloques de escenario que se pueden pisar (nunca peleadores ni HUD).
`EDGELOG=1` (herramienta `run`) imprime cada vez que se aplica.

#Deteccion por sprites (`spr=`): si la linea de `edges.txt` lleva `spr=off1,off2,...` (desplazamientos GFX de las capas del escenario), el parche se aplica en cualquier fotograma en que se dibuje alguno de ellos, sin mirar la paleta. Asi sigue activo durante fundidos, destellos y el fatality del escenario. La firma de paleta queda como respaldo.

## Guarda de fin de fotograma (oscurecimiento escalonado)
Ademas de ignorar el oscurecimiento brusco, `nodim_frame_end` vigila cada bloque de `nodim.txt` al terminar el fotograma: si las entradas que cambiaron
bajan todas por un mismo factor (0.2-0.95, tipico del fundido escalonado de un fatality), el bloque no esta en fundido global (el bloque 01 del HUD no se oscurece)
y el escenario coincide con la firma, se devuelven esas entradas a su valor anterior. Un fundido a negro normal, una carga de escena o la recuperacion no se tocan.
`NODIMLOG=1` imprime lo que decide; `DIMSCAN=1` (herramienta `run`) lista los bloques que se oscurecen de golpe.

## Edge regions: LX/RX and LP/RP (fills/edges.txt)

- `L:y0-y1:bloques` / `R:...` — fixed strip width (mode over the rows of the band) mirrored over the screen edge.
- `LX:` / `RX:` — "extend" regions: the layer ends inside the picture; its texture is mirrored over pure clear-colour pixels.
- `LP:` / `RP:` — per-row width: each row measures its own gap (a pure run of 0x003f from the screen edge, max 12 px) before the first layer pixel, so vertical camera moves (jumps) cannot misalign fixed row bands. Used by `pit2`.
  When the columns beside the gap continue as the columns one period away (the floor repeats every ~375 px; period searched per frame, 366-384), the gap is filled with that real pattern instead of the mirror image.
- `pit2` uses LP/RP over rows 100-253. (The Dead Pool is no longer handled here: see `sprext.txt` below and the fixed side crop.)
- `LS:` = `LP:` plus, at the left limit, completion of the cut lamp: pixels that are not part of any layer yet are copied from the same lamp one period to the right (period searched per row). Nothing is moved.

Nota (LP/RP/LS): una fila solo se rellena si su hueco (tramo puro de color de borrado desde el borde hasta el primer pixel de la capa) mide como maximo 12 px y ese mismo ancho se repite en al menos 16 filas de la region. Asi el cielo vacio junto a una lampara o un poste (pocas filas con otro ancho) no se confunde con un hueco.

## Sprites que se alargan (`fills/sprext.txt`)
Linea: `desplazamiento_hex AnchoxAlto left|right|up|down [ajuste]`. `left`/`right` dibujan la copia como imagen espejo; `up`/`down` repiten el sprite una altura mas arriba/abajo (columnas que el propio juego apila), sin voltearlo y solo dentro de la pagina visible. Cuando el juego dibuja ese sprite (mismo offset y tamano en la ROM grafica), el blitter lo dibuja una segunda vez como su propia
imagen espejo junto al borde indicado, primero en una pagina auxiliar y copiando solo los pixeles que nadie ha dibujado todavia (VRAM 0 o 0x3f). Es como si el sprite del juego
fuera mas ancho: se usa su propio arte, con su paleta, y respeta el orden de capas. Reglas actuales: la banda de acido de The Dead Pool (`570439e 244x33 left|right`), que con la camara
en un limite dejaba un triangulo vacio junto a la rampa, y las columnas de The Portal (`5a1a528 20x97 up`), que al saltar quedaban cortadas en seco bajo el borde superior. Los offsets salen de `DMATR=1 run ...` (columna `off=`).
