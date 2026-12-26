# Version PC (SDL2) - Mac / Windows / Linux

## Compilar
Pasos completos para macOS y Windows en el `README.md` de la raiz (y `docs/MAC.md`, `docs/WINDOWS.md`). Resumen: SDL2 + CMake y `cmake -S . -B build && cmake --build build` -> `build/mk2pc`.
- Ejecutar: `./mk2pc [carpeta_con_las_ROMs]` (los archivos de mk2.zip descomprimidos; por defecto `./roms` junto al programa).
- Corregido (v2): el DMA ahora termina en el ciclo exacto (antes se detectaba al final de cada tramo y el texto/sprites se cortaban); presentacion sincronizada con el monitor.
- Estado: el nucleo y los PNG/mods estan probados en el sandbox; **`pc/main.cpp` (SDL) solo paso una comprobacion de sintaxis contra un SDL simulado: no se ha ejecutado**.

## Controles (editables en mk2pc.ini, `key.p1.up=W` ...)
P1: flechas, Z=puñetazo alto, X=puñetazo bajo, C=bloqueo, V=patada baja, B=patada alta. P2: IJKL, 7 8 9 0 -.
5/6 moneda, 1/2 start, F2 test, Esc menu (Controles > Enter para cambiar una tecla), P pausa, F12 captura (carpeta de datos > screenshots; tambien Ctrl+S, y en Mac Cmd+S o Fn+F12, porque F12 a secas es la tecla del volumen), F11 pantalla completa, Tab (mantener) avance rapido. Mandos: cruceta/stick + Y/X/A/B/RB, Start, Back=moneda.
Los bits (IN0/IN2) y el nombre de cada boton estan comprobados mirando cada golpe en el juego.

## Opciones
- Free play fijo: DIP coinage = Free Play y fuente = DIP (`DSW=0xFC8D`). Probado: con solo Start llega a elegir luchador.
- Volumen: ganancia de salida x1..x16 (por defecto x8); el audio original es muy bajo y el DSP no tiene volumen maestro.
- Sombras: el juego las dibuja como siluetas negras (blitter modo 8, paleta 0, color 0x0F). Se marcan por pixel y se mezclan al % elegido (50 por defecto, 100 = original).
- Mods de sprites: se quito del menu (el motor sigue en el nucleo). Los arreglos de graficos iran como parche de assets originales (ver docs/ASSETS.md).

## Ocultar basura de transición
El arcade original muestra 1–2 fotogramas con gráficos/paletas incorrectas al pasar del Battle Plan a la pelea (VRAM antigua con paleta nueva).
Detección: fundido global a negro (paletas bajando) + pantalla ya negra → se muestra negro hasta que el juego sube paleta de nuevo (carga de la pantalla nueva).
Opción de menú «Ocultar basura de transicion» (ini: `hide_junk`). En el runner: `keepjunk` la desactiva.

## Vibracion del control
Opcion **Vibracion del control** (SI por defecto, clave `rumble`). El juego guarda la vida de los dos luchadores en la RAM (palabra 0x5E50 = P1, barra izquierda; 0x5E44 = P2, barra derecha; 161 = llena). Un golpe = la barra empieza a bajar 1 punto por cuadro tras 3 cuadros quietos; hay pulsos mas fuertes al acumular 12 y 24 puntos de dano y uno largo en el KO. Logica comun en `src/rumble.h`; se envia con `SDL_GameControllerRumble`. Los primeros ~1,5 s de cada pelea se ignoran (las barras se animan al llenarse).

## Anuncio Comic Book / CD
Opcion **Anuncio Comic Book/CD** (por defecto NO): es el DIP switch original (bit 0x0800 de la palabra de DIP) que quita del attract la pagina "Collectors Edition Comic Book and Compact Disc" que sigue a Longest Winning Streaks. Clave `comic_ad` en `opciones.ini`.

## Dificultad de la CPU
Menu de opciones : **Dificultad de la CPU** 1 (muy facil) .. 5 (muy dificil). Es el ajuste original del arcade
(Test Menu > Game Adjustment > Computer Difficulty): se guarda en el CMOS (palabra 2107, byte bajo) con su byte de checksum (palabra 2217).
Se aplica al empezar la siguiente partida (la RAM del juego recibe nivel-1 en la palabra 0x61AD). En ini: `difficulty=1..5`. Herramienta `run`: `diff=N@FRAME`, `dsw=HEX` (p. ej. `fc8c` = Test Menu).
Nota: el arcade no hace que la CPU ejecute fatalities; este ajuste solo la hace mas agresiva y dura.

## Menu nuevo (fase 1)
- En el modo atract, **START** (tecla `1` o START del mando) abre el menu nuevo sobre el logo del dragon (el juego se pausa). `ARCADE` inserta moneda y empieza la partida; `OPTION` tiene las opciones de siempre. Atras (Esc / B) cierra el menu y el atract sigue.
- El fondo es el ultimo logo del titulo visto en el atract (se guarda en `titulo.cache` junto al `.ini`). La primera vez, hasta que el atract muestre el logo (~45 s), el menu sale sobre la imagen congelada.
- Sonidos: mover/aceptar usan los comandos de sonido del selector de personajes (por ahora "atras" suena igual que mover).
- Menu tecnico: `Esc`, `F1` o el boton Guide. Barra con el icono de la app (Back, Reset, Quit, Resume; Reset y Quit piden una segunda pulsacion) y pestanas GAME, DISPLAY y CONTROLS. Q/E o LB/RB cambian de pestana, Supr o X devuelve el valor de fabrica; tambien funciona con el raton.

## Opciones nuevas (menu de START) y menu viejo
- Menu nuevo -> OPTION: Dificultad, Tiempo limite (30/60/99/infinito), Velocidad del juego (0.8x/1x/1.25x/1.5x), Config. pantalla (aspecto, suavizado; en PC tamano de ventana y pantalla completa), Config. botones (mapa de los 5 botones del mando, y ademas "Teclado"), Audio (volumen) y Vibracion. Los mandos PS3 / PS4 / PS5 muestran sus simbolos en Config. botones; los demas, letras. No hay que guardar nada a mano: lo que cambia (opciones, botones, colores, ranking, puntuaciones) se escribe solo cada segundo, al cerrar un menu y al salir.
- El tiempo limite escribe los digitos del reloj del round (RAM 0x69ce/0x69d0). Los ajustes se guardan en el .ini.

## Menu principal, pausa, practica, lista de comandos y prueba de sonido
- **START en el atract** abre el menu principal siempre sobre la pantalla de titulo (bucle creado desde tu ROM): ARCADE, PRACTICE, OPTION.
- **PRACTICE**: como ARCADE pero con vida infinita para los dos luchadores y sin tiempo; la CPU pelea normal. Termina al salir al menu.
- **START en una pelea** (P1) abre el menu de PAUSA sobre la pelea congelada: REANUDAR, LISTA DE COMANDOS, OPTION, SALIR AL MENU (reinicia el juego y vuelve al menu principal). P2 sigue entrando con su START como siempre.
- **LISTA DE COMANDOS**: especiales y finalizadores de los 12 luchadores mas una pagina "COMUN"; abre en el personaje de P1; izquierda/derecha cambia de personaje, arriba/abajo desplaza. Datos de `src/cmdlist.h` (MKKomplete / MKII FAQ rev. 16, version 3.1).
- **OPTION > PRUEBA DE SONIDO**: solo musica (comandos DCS `00,xx`; 35 pistas distintas, la 27 es la del selector de personaje). Los nombres de las demas aun son genericos.
- RAM usada: 0x601f (0 = atract), 0x5e50/0x5e44 (vida P1/P2) y sus espejos 0x602f/0x60ec, 0x6b38 (id del luchador de P1), 0x69ce/0x69d0 (reloj del round).

## Fuentes del menu
Las dos fuentes (la del prologo del juego, de 8 px, para los textos pequenos, y la de 15 px para titulos y opciones grandes; siempre en un color plano con sombra, como en el juego) son las de la propia ROM de graficos del juego: se leen al arrancar (`src/romfont.cpp`, que solo guarda las direcciones de los glifos). Los caracteres que la ROM no tiene (`.`, `\`, `_`, corchetes) se derivan de otros glifos; las minusculas usan las mayusculas. Con una ROM distinta el programa avisa y no arranca.

## Fondo animado del menu principal
El menu principal fuerza la pantalla de titulo del modo attract (logo con los truenos animados) y la mantiene en bucle detras del menu hasta empezar la partida.
- El bucle (92 fotogramas exactos, 54,7 Hz) se crea desde tu ROM la primera vez (`make_title_loop_file`, `src/romdata.cpp`) y se guarda como `title_loop.bin` en la carpeta de datos; se reproduce sin emulacion.
- Hasta que exista, el fondo es gris oscuro.

## Color Edit (menu principal > COLOR EDIT)
- Rejilla de 12 luchadores -> tira de paleta (los ~60 colores reales que usa cada luchador) -> barras R/G/B (0-31). `RESET COLOR` / `RESET ALL` al final de las barras.
- Autoguardado al confirmar (B en las barras): `mk2pc.ini` (`color.<id>=indice:hex,...`) (solo se guardan las diferencias).
- En la seleccion de personaje: **START** elige con los colores personalizados (internamente se convierte en puñetazo alto); cualquier boton normal elige con los originales. P1 y P2.
- Datos: `fighter_colors.bin` (paletas, animacion idle de cada luchador y retrato de la seleccion; formato `MK2D`). Se crea desde tu ROM la primera vez (`make_fighter_colors`, `src/romdata.cpp`) y se guarda en la carpeta de datos.
- El arcade mueve a cada luchador de bloque de paleta segun el combate (bloque 2 en la 1.ª pelea, otro en las siguientes): el programa busca en cada momento el bloque que realmente contiene su paleta y solo toca ese, y solo durante la escena de pelea.
- En combate solo se sobrescriben las entradas que el juego no haya cambiado (fatalities, congelados y fundidos siguen funcionando). Con espejo (mismo luchador en P1 y P2) el color de P2 no se aplica.


## VERSUS y controles
- VERSUS solo se puede elegir con dos mandos conectados (el teclado no cuenta); si no, aparece al 50 % de brillo y al pulsarlo muestra "VERSUS NEEDS TWO CONTROLLERS".
- BUTTON CONFIG muestra a P1 a la izquierda y a P2 a la derecha (como MvC); cada mando cambia solo su lado, con su propio cursor (el teclado edita P1 y abre la pagina KEYBOARD). Se guarda como `pad=` y `pad2=` en el .ini; la columna de P2 se ve atenuada si no hay mando 2.

Color Edit note: the custom colours now persist through Raiden's win pose, later rounds and the CONTINUE screen (the palette block is re-checked every 8 frames and only released after a long mismatch).

## Ranking de luchadores (OPTION > RANKING)
- Cuenta peleas y victorias por luchador solo de jugadores humanos (P1 siempre, P2 cuando el arcade lo marca como persona). PRACTICE no cuenta.
- Una pelea se cuenta cuando se llenan las barras de vida tras la intro; una ronda se gana cuando la vida del rival llega a 0; dos rondas = victoria de la pelea.
- Se guarda en `mk2pc.ini` (`rank=peleas:victorias,...` por id de luchador). La pantalla ordena por peleas y muestra barras (azul = peleas, amarillo = victorias). OK dos veces borra todo.

## Recorte fijo
La imagen se recorta siempre 12 px por la izquierda y 12 por la derecha (376x254; `CROP_X` en `pc/main.cpp`), con ASPECT = ORIGINAL (proporcion 376:254) y con 4:3 (la imagen recortada se estira a 4:3). Tambien afecta a las capturas de pantalla. No es una opcion.
