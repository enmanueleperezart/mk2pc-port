# Changelog

*(Español más abajo.)*

## 1.1.1 — 2026-12-27

### Downloads
- **Windows and macOS:** the packages now carry the official SDL2 2.32.10. The previous ones carried a compatibility layer that needs SDL3 installed, so the game did not start on computers without it.
- **macOS:** the app now runs on macOS 10.15 or later. The previous package was built for macOS 15.
- The game itself has not changed.

## 1.1 — 2026-12-27

### VERSUS
- **SELECT STAGE always opens.** It could fail to appear, or appear before player 2 had chosen a fighter. It now opens once both fighters are chosen, also when the countdown chooses for somebody.
- **The fight takes place on the chosen stage**, and the "BATTLE" screen shows the name of that stage.
- **START chooses the Color Edit colours for player 2 too.** It was ignored when player 1 had already chosen.

### Stages
- **The Tower:** the clouds no longer keep colours of the previous screen.
- **The Pit II:** the lamps, the floor, the ribs under the bridge and the front rail are completed at both ends of the bridge. The cut could be seen when the camera was forced past the limit, for example with Raiden's torpedo.
- **End of a round:** the sky no longer turns black for a few frames in the stages where it did.

### Fatalities
The arcade changes the flat colour of the background and the drawing of the stage in different frames. The sky, or the holes of a grating, turned white alone and then the screen was left empty. The stage now keeps its background until there is one single white flash. It applies to:
- **Scorpion:** Toasty.
- **Raiden:** electrocution and explosive uppercut.
- **Sub-Zero:** deep freeze and ice grenade.
- **Kitana:** kiss of death.
- **The Pit II, stage fatality:** the sky no longer turns black just before the change of scene, and the first frame after it no longer shows the previous pose. The ground still starts as a small square and grows, as in the arcade.

### Portal to Goro's Lair (hidden fighters)
- The whole animation of the question mark was hidden behind a black screen. It is now shown.
- The question mark no longer breaks into noise when it grows. Enlarged sprites were read incompletely from the graphics ROM.
- It no longer disappears for one frame before it shrinks.
- No stray text and no half-drawn stage when the fight in Goro's Lair begins.

### Defeat of Shao Kahn
- The stages that flash before the explosion are always complete: no half-erased stages, no sky of one stage behind another.
- Kahn in The Armory, the last of those flashes, was hidden behind a black screen. It is now shown.
- Two wrong frames before Kahn turns grey are gone: the crowd with wrong colours and the arena half erased.
- In the last hits and in the explosions, the sky and the drawing of Kahn's Arena appear and disappear in the same frame. The empty purple screen is gone.
- When the arena fades out, its sky fades with it. It used to blink between black and purple.

### Endings
- **All fighters:** the black hole at the top of the second page is filled with the missing stone tile.
- **All fighters:** clean black between pages one and two, and before "Cast of Characters". Loose pieces and one frame with wrong colours could be seen.
- **Raiden:** he wears his own turquoise in both pictures. The arcade draws him with the colours of another character.

## 1.0 — 2026-12-26
- First public version for Windows, macOS and Linux. See the features in [README.md](README.md).

---

# Cambios (español)

## 1.1.1 — 27-12-2026

### Descargas
- **Windows y macOS:** los paquetes llevan ahora la SDL2 2.32.10 oficial. Los anteriores llevaban una capa de compatibilidad que necesita SDL3 instalada, y el juego no arrancaba en los equipos sin ella.
- **macOS:** la app funciona ahora desde macOS 10.15. El paquete anterior estaba compilado para macOS 15.
- El juego no cambia.

## 1.1 — 27-12-2026

### VERSUS
- **SELECT STAGE se abre siempre.** Podía no aparecer, o salir antes de que el jugador 2 eligiera. Ahora se abre cuando los dos luchadores están elegidos, también si elige la cuenta atrás.
- **La pelea es en el escenario elegido**, y la pantalla "BATTLE" muestra su nombre.
- **START también elige los colores de Color Edit para el jugador 2.** Se ignoraba si el jugador 1 ya había elegido.

### Escenarios
- **The Tower:** las nubes ya no conservan colores de la pantalla anterior.
- **The Pit II:** los faroles, el suelo, las costillas de debajo y la barandilla delantera se completan en los dos extremos del puente. El corte se veía al forzar la cámara más allá del límite, por ejemplo con el torpedo de Raiden.
- **Final de ronda:** el cielo ya no se pone negro unos cuadros en los escenarios donde pasaba.

### Fatalities
El arcade cambia el color plano del fondo y el dibujo del escenario en cuadros distintos. El cielo, o los huecos de una reja, se ponían blancos solos y luego la pantalla quedaba vacía. Ahora el escenario conserva su fondo hasta un único destello blanco. Afecta a:
- **Scorpion:** Toasty.
- **Raiden:** electrocución y uppercut explosivo.
- **Sub-Zero:** congelación y granada de hielo.
- **Kitana:** beso de la muerte.
- **The Pit II, stage fatality:** el cielo ya no se pone negro justo antes del cambio de plano, y el primer cuadro de después ya no muestra la pose anterior. El suelo sigue empezando como un cuadrito que crece, igual que en el arcade.

### Portal a Goro's Lair (luchadores ocultos)
- Toda la animación del signo de interrogación quedaba tapada en negro. Ahora se ve.
- El signo de interrogación ya no se rompe en ruido al crecer. Los dibujos ampliados se leían incompletos de la ROM de gráficos.
- Ya no desaparece un cuadro antes de encogerse.
- Sin textos sueltos ni escenario a medio dibujar al empezar la pelea en Goro's Lair.

### Derrota de Shao Kahn
- Los escenarios que destellan antes de la explosión salen siempre completos: ninguno a medio borrar ni con el cielo de otro.
- Kahn en The Armory, el último de esos destellos, quedaba tapado en negro. Ahora se ve.
- Fuera los dos cuadros malos antes de que Kahn se vuelva gris: el público con otros colores y la arena a medio borrar.
- En los últimos golpes y en las explosiones, el cielo y el dibujo de Kahn's Arena aparecen y desaparecen en el mismo cuadro. Ya no queda la pantalla morada vacía.
- Al apagarse la arena, su cielo se apaga con ella. Antes parpadeaba entre negro y morado.

### Finales
- **Todos los luchadores:** el hueco negro de arriba en la segunda página se rellena con la baldosa que faltaba.
- **Todos los luchadores:** negro limpio entre las páginas uno y dos, y antes de "Cast of Characters". Se colaban trozos sueltos y un cuadro con los colores cambiados.
- **Raiden:** lleva su turquesa en las dos imágenes. El arcade lo dibuja con los colores de otro personaje.

## 1.0 — 26-12-2026
- Primera versión pública para Windows, macOS y Linux. Las funciones están en [README.md](README.md).
