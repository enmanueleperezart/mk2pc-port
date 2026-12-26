# MK2 PC

Nucleo en `src/` (TMS34010 de MAME + blitter DMA + mapa T-Unit + sonido DCS con ADSP-2105 emulado); solo cambia la capa de plataforma (`pc/`, SDL2).

## Estado
- PC (SDL2): menus, opciones, Color Edit, sonido DCS emulado, guardado en `mk2pc.ini` / `cmos.bin`. Ver docs/PC.md.
- macOS: paquete `.app` autocontenido (`tools/make_mac_app.sh`). Ver docs/MAC.md.
- Windows y Linux: `tools/make_win.sh`, `tools/make_linux.sh`; los paquetes los compila GitHub Actions (`.github/workflows/build.yml`).
- Rendimiento: el nucleo usa render con tabla RGB555->RGBA, registro de desplazamiento perezoso, blitter rapido y lectura directa de la ROM de programa.

## Sin datos de la ROM en el repositorio
Fuentes, fondo del titulo, datos de Color Edit, parches de relleno e icono se crean en el equipo del jugador, desde su ROM, la primera vez (ver `src/romfont.cpp`, `src/romdata.cpp`).

## Huecos de arte (hecho)
Dos pantallas dejan una franja que el juego nunca dibuja (el monitor del arcade la ocultaba): 5 filas abajo en el selector de personajes y 3 filas arriba en
"continue". `Fills::apply_gaps` (`src/fills.cpp`) las detecta por la propia imagen (el borde esta vacio a lo largo de toda la linea y la linea contigua esta dibujada)
y las completa con la imagen espejo de los pixeles reales vecinos. No hay PNG ni firmas. Debe verse igual 3 fotogramas seguidos (para no actuar en un barrido).
Los lados no se completan: el programa PC recorta de forma fija 12 px por la izquierda y 12 por la derecha (`CROP_X` en `pc/main.cpp`), que oculta el prologo (7 columnas),
el Battle Plan (4 a 6 columnas) y los bordes de los escenarios. Arriba y abajo no se recorta.

## Sprites que se alargan (hecho para The Dead Pool)
La banda de acido de The Dead Pool (sprite `570439e`, 244x33, paleta 19) empieza en x=196 y no cubre la pantalla con la camara en el limite izquierdo. `fills/sprext.txt` hace que el blitter dibuje
una copia espejo de ese sprite a su izquierda, solo sobre pixeles vacios (`TUnit::extend_sprite`). Sustituye a la antigua regla `deadpool` de `edges.txt`; el borde derecho de ese escenario lo oculta el recorte lateral.
Pendiente: comprobar si el recorte de 12 px basta para Pit II y, si es asi, quitar tambien su regla.

## Cambios de menu y pantallas (26 dic 2026, 2)
- Texto de credito del juego ("FREE  PLAY", hueco de 12 bytes en la imagen del programa, `TUnit::set_credit_text`): en attract (titulo) se deja en blanco y en el resto (continue) dice PRESS START.
- START en attract abre primero la pantalla de titulo (bucle de la ROM) con los truenos de la intro (ver mas abajo); un segundo START abre el menu. No hay voz de Shao Kahn.
- Marca "TM" del logo: se redibuja mas pequena y mas a la izquierda al dibujarse el sprite de la mitad derecha del logo (`tunit.cpp`, sprite `4702e4b`); cabe dentro del recorte lateral. El bucle de titulo cambia de cabecera (MK2U) para regenerarse solo.
- Relleno inferior del selector: se repite la ultima fila (sin espejo) y nunca copia pixeles de la paleta 0 (cursor/HUD).
- VERSUS: ya no exige dos mandos.  Despues de un match siempre vuelve al selector (ya no hay opcion para cambiarlo).
- SCREEN CONFIG: VSYNC (SDL 2.0.18+ al instante) y SMOOTHING ahora tambien afecta a la textura de los menus y del titulo.
- Pendiente: nubes del Battle Plan (el cielo son ~20 piezas de las paletas 1a/1b que dejan huecos irregulares) y nubes de The Tower en los fatalities.

## Cambios (26 dic 2026, 3)
- ARCADE / VERSUS / PRACTICE desde el menu empiezan siempre con el juego reiniciado (`FrontMenu::fresh_start`): no queda ladder, rival, escenario ni estado de ronda de una partida arcade perdida.
- Con Color Edit activo, ventana negra al empezar la escena de pelea (8 fotogramas, y hasta 60 mientras no este enganchada la paleta) para que no se vea el color original.
- Barras de vida a plena salud: el relleno verde se ensancha hasta el marco (P1 +2 px, P2 +1 px; `dma_start`).
- La marca TM del logo tambien se corrige en el attract (misma ruta de dibujo).

## Cambios (26 dic 2026, 4)
- Pantalla de intro tras el primer START en el attract: sin texto "PRESS START" encima; suena la musica (00,38) y los truenos (02,33/34/35) en los mismos momentos que el juego (cada 232 fotogramas, en bucle). Ya no se usa (00,5a) (Midway presents) ni (02,1b) (ding de inicio).
- Al salir del menu principal hacia el attract (`from_attract`, `FrontMenu::menu_closed` enlazado a `Menu::on_close`) se reinicia el juego: el attract empieza de cero y con audio.
- VERSUS al perder o acabarse el tiempo (siempre, sin opcion), tanto si sale la pantalla de continue como si el juego cae directo al attract (comprobado con una partida simulada sin ventana): no se pulsa START; se reinicia el juego como al elegir VERSUS en el menu (`versus_inputs` -> `fresh_start` + `inject`), volviendo al selector con el chip de sonido reiniciado (la musica vuelve).
- Intro (primer START del attract): sin musica; solo los truenos (02,33/34/35) mientras se ve esa pantalla. Al pasar al menu principal no suena nada.

## Correcciones (26 dic 2026, 5), comprobadas con golpes reales sin ventana
- Barras de vida: el arreglo anterior solo actuaba con P1 de ancho 160 (en juego real es 161) y con P2 a plena salud. Ahora: P1 x=78 w=161, y P2 siempre que x+w == 432; +1 px.
- VERSUS: el reinicio al selector salta con la primera pieza de los paneles de continue (`TUnit::cont_panel`), antes de que se vean.
- Pantalla "BATTLE: n": las 4 filas de arriba conservaban restos del selector; se completan con la piedra (`Fills::apply_gaps`).
- TM: el bufer temporal era de 16 columnas y se usaban 24 (desbordamiento); ahora 24.

## Revision general (26 dic 2026, 6)
- TIME LIMIT 30 / 60 / INFINITE congelaba la cuenta atras del CONTINUE de arcade (comparte palabras de RAM con el reloj): ahora solo se toca el reloj durante el round.
- "Restart game" (menu Esc) y EXIT TO MENU salen de VERSUS / PRACTICE y limpian el estado (`restart_attract`); los colores custom elegidos no pasan a la partida siguiente.
- Truenos de la intro a velocidad de arcade (`menu_tick`), no a la del monitor. La tecla START del teclado funciona en los menus.
- Icono nuevo (`src/icon.cpp`, `tools/mkicon.cpp`), misma linea que los ports CPS2. `make_mac_app.sh` lo hace desde la ROM si la encuentra (MK2_ROMS, romdir del ini, carpeta roms del usuario) y queda fijo en el .app; en GitHub Actions no hay ROM y queda el generico. No publicar un .app con el icono de la ROM. `MK2_GENERIC_ICON=1` fuerza el generico.
- Battle Plan: el color plano de fondo se divide en dos. Sobre el horizonte, el original (nubes negras); debajo, el tono oscuro que el propio dibujo tiene en los bordes del valle (paleta 1b:32), con lo que desaparece el corte recto de abajo (`TUnit::battle_plan_ground`). No se toca nada de lo que dibuja el juego.
- Fatalities, cielo: en The Tower, The Pit II y Kahn's Arena el cielo (piezas de `fills/nodim.txt` y color plano 3f) conserva exactamente su color; en The Dead Pool el color plano se oscurece tanto como el resto. Los demas escenarios quedan como en el arcade (`TUnit::keep_sky`, `TUnit::flat_sky`; escenario = RAM 0x61ac). Comprobado con Cage, Scorpion y Baraka (P1) y Scorpion y Baraka (P2).

## Colores de las victimas y botones (26 dic 2026, 7)
- Los rivales que reciben un fatality usan sprites con paletas propias (tablas de la ROM: vivas 0x20f22 / 0x20f66, mutilados 0x21920, hinchados 0x3d948, cuarta tabla 0x3d986 sin uso visto) que no coinciden con las que llevaban. `TUnit::death_colors()` las repinta con los colores que llevaba el perdedor (P1, alternativos o COLOR EDIT) segun `src/deathmap.h` (solo numeros de entrada).
- COLOR EDIT reconoce tambien la paleta alternativa (mismo luchador en los dos lados): antes fallaba, p. ej., Kitana contra Kitana.
- Botones: IN0 b6 es la patada alta, IN2 b0 el puño bajo e IN2 b1 la patada baja; los nombres estaban cruzados. Los ini antiguos con botones personalizados se convierten al cargar (`buttons_v2`) para que cada golpe siga en el mismo boton fisico.

## Colores de las victimas, segunda pasada (26 dic 2026, 8)
- `death_colors()` ya no reparte los tonos por posicion: cada entrada conserva su brillo de la ROM y toma el color que la ropa viva tiene a ese brillo (media suave de las entradas `LIVE_CLOTHES`). Antes el negro de los ninjas se teñia y Liu Kang quedaba casi negro. `DEATH_GAIN` compensa los que Midway dibujo mas claros u oscuros.
- Color Edit tras FINISH HIM: un bloque solo se colorea mientras contiene la paleta con la que el luchador peleo (`ce_holds`). Antes se teñian las calaveras del ganador, el cuerpo del robo de alma y la electrocucion.
- Fatalities comprobados con los 12 rivales y Color Edit: Man-Eater, Electrocution, Soul Steal, Hat Decap, Uppercut (Liu Kang) e Ice Shatter 1.

## Color Edit exacto, Reptile, Kidd Thunder y bebes (26 dic 2026, 9)
- Color Edit ya no busca bloques "parecidos" ni recuerda nada entre cuadros: `apply_colors()` compara cada bloque, entrada por entrada y en cada cuadro, con las dos paletas de cada luchador (`ce_holds`, gana la mas cercana) y solo colorea si coincide. Fuera el tapado negro del comienzo del combate. Mismo luchador en los dos lados: el jugador 2 lleva siempre la paleta alternativa.
- Comprobado con un detector automatico (48 partidas, 140 rounds, 9 escenarios, arcade, versus y espejos): 0 pixeles de color fuera del luchador y 0 luchadores sin su color.
- Retrato de Reptile al elegirlo: el juego resta 11 al rojo y 10 al verde y el verde oscuro quedaba gris; `reptile_portrait()` lo conserva.
- Kidd Thunder y los bebes de los Babality tienen paletas propias: `death_colors()` les pone los colores de su luchador (conjuntos 3 y 4 de `deathmap.h`).
- Limite conocido: ninja contra el mismo ninja, el bebe usa el mismo bloque que el ganador y sale con el color de este.
- El robo de alma de Shang Tsung se queda como en el arcade (decision del usuario).
- Pose de victoria de Raiden: al apagarse el relampago, el filtro de restos entre pantallas tapaba de 1 a 3 cuadros en negro (creia que cambiaba la escena). Las dos reglas de "imagen vieja con paleta nueva" no actuan con un luchador derrotado y el otro en pie (`beaten`).

## Menus y compilacion (26 dic 2026, 10)
- Letras de los menus en un color plano con sombra (rojo titulos, amarillo elegido, blanco el resto; `menu_text_big`), sin degradados. Textos pequenos con la fuente del prologo de la ROM. Menu de pausa centrado; titulos a un solo tamano, menu principal a 1,5x (`text_mid`), sin lineas de adorno. OPTION en una pelea: solo pantalla, botones, audio y vibracion.
- `src/romset.h`: lista de los 20 archivos (L3.1) con su CRC32; se aceptan con otros nombres. `tools/romcheck.cpp` los revisa.
- Los scripts dejan el resultado en `builds/` (antes `dist/`); el de Mac avisa de las ROMs, las comprueba y compila siempre desde cero.
- Fuera BACKUP (y "Save game" del menu tecnico). `save_all()` compara con lo ultimo escrito y guarda cada segundo solo lo que cambio; `Options::write_safe` escribe en un temporal y lo renombra.
- BUTTON CONFIG: `Hooks::pad_style` (tipo de mando de SDL o fabricante Sony) elige simbolos de PlayStation (`menu_ps_button`) o letras, por jugador.
- Lineas de ayuda de todos los menus con `hint()`: con mando de PlayStation, B y OK salen como circulo y cruz.
- VIBRATION: al activarla vibra el mando que la activo; si no puede, aviso al pie.
- Menu tecnico (ESC) nuevo: `src/techmenu.h`, escrito desde cero (medidas y colores tomados de capturas de los ports CPS2 del usuario; su codigo es GPL-3.0 y no se ha usado ni abierto). Lienzo de 672 de alto y ancho segun la ventana, letras de la ROM, icono de la app arriba.
- Parpadeos negros de VERSUS: el filtro de transiciones ya no tapa las cargas de paleta que no tocan nada visible (retratos cargados desde el selector) y, en los cortes secos, deja la imagen anterior con sus colores en vez de negro (`hold_pal`).
- Sonido de volver / salir / opcion no disponible: comando 02,15 (la confirmacion del jugador 2 en el selector). Al salir por un reinicio del juego se espera medio segundo (`FrontMenu::leave`) para que se oiga.
- "Pong" al volver al menu: era el tono de encendido de la placa DCS (2,4 s despues de cada reinicio si la CPU principal esta en pausa; mientras tanto ignoraba los sonidos del menu). `TUnit::reset` manda 00,00 y salta el autotest.
- SELECT STAGE (VERSUS): tras elegir luchadores (modo 4) se abre `P_STAGE`; el escenario se impone en 0x61ac (0-9; 9 = Goro's Lair, cuyo "NO NAME" se cambia en memoria). Imagenes y pared de piedra en `stages.bin`, sacadas de la ROM la primera vez (`make_stage_pictures`).
- Color Edit en los fundidos a negro: `ce_faded` (la paleta igual pero mas oscura conserva los colores editados).
- Retrato de Reptile: se compara con su paleta en la ROM (0x5dab4) y se busca en todos los bloques.
