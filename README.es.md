<div align="center">

[![English](https://img.shields.io/badge/lang-English-1c2233?style=for-the-badge)](README.md)
[![Español](https://img.shields.io/badge/idioma-Espa%C3%B1ol-dc1e2e?style=for-the-badge)](README.es.md)

<img src="docs/images/banner.jpg" alt="Spider-Man 2 (Xbox original, 2004) para Nintendo Switch, un port homebrew no oficial" width="100%">

# Spider-Man 2 (Xbox) para Nintendo Switch

**Un port homebrew no oficial de la versión de *Spider-Man 2* para la Xbox original (Treyarch, 2004) a Nintendo Switch.**<br>
El código del propio juego, recompilado de antemano para el procesador de la Switch, con el sistema de la Xbox
reconstruido a su alrededor. Trae tu propia copia del juego, desbloquea el port con ella en tu navegador (también
en tu móvil) y balancéate por Nueva York.

[![Última versión](https://img.shields.io/github/v/release/SantiBros/SpiderMan2-2004-NX?include_prereleases&style=for-the-badge&label=versi%C3%B3n&color=dc1e2e&logo=github&logoColor=white)](../../releases)
[![Descargas](https://img.shields.io/github/downloads/SantiBros/SpiderMan2-2004-NX/total?style=for-the-badge&label=descargas&color=1c2233)](../../releases)
![Estado: jugable](https://img.shields.io/badge/estado-jugable-2ea043?style=for-the-badge)
![Nintendo Switch homebrew](https://img.shields.io/badge/Nintendo%20Switch-homebrew-1c2233?style=for-the-badge)
![Xbox original, 2004](https://img.shields.io/badge/Xbox%20original-2004-1c2233?style=for-the-badge)
![Atmosphère](https://img.shields.io/badge/CFW-Atmosph%C3%A8re-1c2233?style=for-the-badge)
[![Licencia: MIT](https://img.shields.io/badge/licencia-MIT-1c2233?style=for-the-badge)](LICENSE)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-apoya%20el%20port-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/S4I32A0WMU)

**[⬇ Página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/)** · [Instalar](#cómo-instalar) · [Controles](#controles) · [Menú de depuración](#menú-de-depuración) · [Estado](#estado) · [Preguntas frecuentes](#preguntas-frecuentes) · [Solución de problemas](docs/INSTALL.es.md#solución-de-problemas) · [Cambios](CHANGELOG.md) · [Cómo funciona](docs/TECHNICAL.md)

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/S4I32A0WMU)

<img src="docs/images/thanks-1000.es.jpg" width="100%" alt="Un logro de la comunidad: más de 1000 descargas y contando. ¡Gracias! A todos los que jugaron el port, lo probaron en su consola, reportaron un error con su carpeta logs o lo compartieron: este logro es de ustedes.">

**¡Gracias, lanzarredes! 🕸️**<br>
Versión tras versión, el port ya llegó a las 1000 descargas. Cada carpeta `logs`, cada prueba en otra consola, cada
foto de un error y cada vez que lo compartieron hicieron mejor la siguiente versión.

Si estás disfrutando el port, una ⭐ en este repositorio ayuda a que más jugadores lo encuentren. Y si algo falla,
abre un [issue](../../issues) con tu carpeta `logs`: así empieza la siguiente corrección.<br>
**¡Nos vemos columpiándonos por Nueva York!**

</div>

> [!IMPORTANT]
> **No se incluye ningún archivo del juego, ni en este repositorio ni en las versiones publicadas.**
> Necesitas tu propia copia de *Spider-Man 2* para la **Xbox original**. Las versiones publicadas traen el port
> **bloqueado**: solo se abre con el `default.xbe` de tu juego, en la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/) en tu
> navegador (un móvil Android o un computador), o lo compilas a partir de tu juego en un computador. Por favor, no
> pidas archivos del juego en los issues y nunca los subas a ningún sitio, ni el `.nro` desbloqueado: contiene
> código hecho a partir del juego.
>
> Este port es **solo para la versión de la Xbox original (2004)**. Las versiones de PlayStation 2,
> GameCube, PC, Game Boy Advance, Nintendo DS y PSP son programas distintos y no sirven, y tampoco los
> juegos de *Spider-Man* más nuevos.

> [!NOTE]
> **Jugable en la Switch.** El port se ha jugado en una Switch Lite, en modo portátil: la 0.1.0 iba fluida a 480p,
> al propio ritmo del juego de 30 imágenes por segundo, con su música, efectos de sonido y voces. Se reportó que la
> 0.2.0 y la 0.2.1 iban lentas y se congelaban, sobre todo en 16:9: sus registros muestran al juego esperando a la
> tarjeta SD. La 0.2.2 y la 0.2.3 lo arreglan, y los [reportes](#se-buscan-testers) sobre cómo va son bienvenidos,
> igual que sobre jugar en el dock, que todavía no se ha comprobado en una consola. Antes de la 0.2.3 las partidas
> guardadas no cargaban. Se reportó que la 0.3.0 iba mucho más lenta que la 0.2.3: su registro muestra pausas largas
> mientras se preparaban shaders, y la 0.3.1 lo arregla.

> [!TIP]
> **Novedades de la 0.5.1: los iconos de botones son los de la Switch, una página de controles en el menú de pausa
> y un overclock medio.** Los avisos del juego ahora muestran el botón de la Switch que hay que
> pulsar: con la disposición por posición, la predeterminada, su A muestra **B**, los gatillos **ZL** y **ZR**, Start y
> Back **+** y **−**. En la pantalla de pausa, **−** abre una página con todos los controles, las combinaciones del
> port (modo foto, el HUD, el menú del port) y las del modo foto. El overclock Recomendado ahora es medio, como en
> el port de Pepperland: CPU a 1581 MHz, GPU a 614,4 MHz y la memoria como está. OpenGL vuelve a dibujar el juego de
> forma predeterminada: deko3d queda como opción experimental, porque su primer arranque cerró el port en una Switch
> Lite. Cada novedad se puede desactivar en la página Remaster.

> [!TIP]
> **Novedades de la 0.5.0: modo foto, un botón para el HUD, 54 logros y el renderizador deko3d.** Mantén **−** y
> pulsa **L3** para detener el juego y mover una cámara libre por la escena, con zoom y seis filtros (blanco y negro,
> sepia, cómic, vintage, noir, vívido); el botón de captura de la Switch guarda la foto. Mantén **−** y pulsa **R3**
> para ocultar o mostrar el HUD mientras juegas. Los 40 premios del juego ahora son logros, con 14 más del propio
> port, cada uno con su ícono en pixel art: aparece un aviso cuando se desbloquea uno, y el menú de depuración los
> lista todos. Y el port puede dibujar con **deko3d**, la API gráfica propia de la Switch, que le exige menos a la CPU
> que OpenGL (experimental desde la 0.5.1, con OpenGL como predeterminado). **[Antes de que empiece el juego](#antes-de-que-empiece-el-juego)**,
> un menú dibujado con el arte del propio juego te deja jugar en **Modo Original** (el juego tal como salió en Xbox) o
> **Modo Remaster** (con todo lo anterior), y elegir el archivo del juego, la API gráfica, el overclock (desactivado
> a menos que lo actives) y los demás ajustes, o ver tus logros.

> [!TIP]
> **Novedades de la 0.4.1: funciona el disco europeo en francés, alemán y español.** "Spider-Man 2 (Europe)
> (Fr,De,Es)" es una compilación posterior del juego a la de EE. UU., así que la 0.4.0 lo rechazaba; ahora la página
> de instalación y el port convierten su `default.xbe` en el admitido con un pequeño parche, bloqueado con tu propio
> juego, y usan sus propias voces y películas. Pon **Voices** en Français, Deutsch o Español, con los textos en
> cualquier idioma.
>
> **Novedades de la 0.4.0: actualizaciones desde el port, voces en otro idioma, ediciones europeas, un 16:9 más
> cercano y la disposición de botones de la Switch.** La nueva fila **Update** del menú de depuración descarga la
> versión más reciente desde su release en GitHub (cada actualización cuenta como una descarga allí), la desbloquea
> en la consola con tu propio juego y la instala: después de esta, ya no hace falta computador ni móvil. **Voices**
> elige el idioma de los personajes aparte del de los textos, entre las voces que tenga tu copia: los discos
> europeos traen francés, alemán y español, o italiano. Una **edición europea** funciona si su código de juego es el
> de la de EE. UU. (el port y la página de instalación lo comprueban), y desde la 0.4.1 la de francés, alemán y
> español en todo caso. **16:9, close view** muestra a Spider-Man y la
> ciudad un tercio más grandes, con un HUD un décimo más grande. El nuevo ajuste **Buttons** asigna A a A, B a B,
> X a X e Y a Y si prefieres las letras de la Switch a las posiciones de la Xbox. En 16:9 las cinemáticas ahora
> llenan la pantalla y los marcadores del minimapa vuelven a estar sobre el mapa, y el texto en italiano ya no sale
> en francés.
>
> **Nuevo en la página de instalación: todas las versiones para elegir.** Su menú de versiones tiene todas desde
> la 0.0.8 hasta la 0.3.1, con la más reciente ya elegida. Cada una dice si es la recomendada, si funciona con
> problemas conocidos o si es una prueba temprana que no arranca en una Switch, sus cambios principales y qué tener
> en cuenta. Y el paso 1 ahora detalla todos los tipos de archivo que acepta.
>
> **Novedades de la 0.3.1: más fluida que la 0.3.0.** Un registro de la 0.3.0 mostraba el juego detenido hasta 2
> segundos seguidos, con el contador bajando a 1–14 imágenes por segundo, mientras se preparaban shaders: la lista
> que guarda el port se había descartado. La 0.3.1 la conserva. También quita una medición de la GPU que la 0.3.0
> hacía en cada imagen, que con el driver de la Switch puede hacer que el procesador espere al chip gráfico, y el
> filtro CRT y el CRT TV no cuestan nada mientras están apagados. Y una decoración nueva para el 4:3: un **televisor
> CRT de los 2000**, plateado, con altavoces estéreo, las entradas A/V y un tubo de pantalla plana, como los
> televisores en los que se jugaba el juego.
>
> **Novedades de la 0.3.0: instala desde tu móvil, y el mapa en 16:9 arreglado.** Ya no hace falta un computador:
> la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/) desbloquea el port con tu propio juego en tu navegador, en un móvil
> Android o un computador, y te da la carpeta para tu tarjeta SD. En 16:9 los iconos del mapa de la ciudad
> (Spider-Man, las estrellas azules, los iconos de $) ahora están en su sitio y se mueven con el mapa, y los lados
> difuminados del 4:3 cuestan menos a 720p y 1080p. Y para el aspecto retro: un **filtro CRT** (líneas de barrido,
> las franjas de color de la pantalla, brillo, cristal curvo) y una decoración nueva para el 4:3, **CRT TV**, la
> imagen en un televisor antiguo con su mueble de madera y sus perillas.
>
> **Novedades de la 0.2.3: las partidas guardadas cargan, y el 16:9 no se congela.** Las partidas se guardaban pero
> nunca se podían cargar ("unable to load saved game"): ahora cargan, también las que ya tienes en la tarjeta, y se
> guarda una copia en `sdmc:/config/SpiderMan2Xbox/save/` por si una actualización reemplaza la carpeta. Además, los
> registros de un tester con la 0.2.1 mostraban el 16:9 congelándose hasta 4 segundos mientras el juego esperaba a
> que la tarjeta SD escribiera el registro: ningún hilo del juego escribe ya en la tarjeta.
>
> **Novedades de la 0.2.2: 16:9 sin el bajón.** En 16:9 el port escribía una línea en su registro de la tarjeta SD
> varias veces por imagen, y el juego esperaba cada escritura. Eso se acabó, y ninguna línea del registro espera ya
> a la tarjeta. Y una decoración nueva para el 4:3: **suit sides**, la telaraña con los colores del traje, rojo, azul
> y negro.
>
> **Novedades de la 0.2.1: más rápida.** El port pone los relojes para el juego por sí solo (**Auto**, el nuevo
> valor de fábrica), mantiene el HUD en 4:3 con 16:9 con mucho menos costo, y a 720p y 1080p solo agranda la imagen
> principal. 1080p ahora es para jugar en el dock.
>
> **Novedades de la 0.2.0**
> - **Imagen más nítida**: dibuja el juego, con sus videos, a **720p** (píxel a píxel en la pantalla portátil) o
>   **1080p**, desde el menú de depuración, en vez de los 480p de la Xbox.
> - **Pantalla completa 16:9, sin estirar nada**: el juego trae una cámara panorámica propia que Treyarch nunca
>   activó. El port la enciende: se ve más ciudad a los lados, y el HUD, los menús y los videos conservan su forma
>   4:3 en el centro.
> - **O 4:3 con algo a los lados** en vez de franjas negras: la imagen desenfocada o una telaraña.
> - **Vibración** en los Joy-Con y el Pro Controller: Off, Low, Medium o High. Si el juego deja una vibración
>   encendida, se apaga sola a los 2 segundos.
> - **Escalado más nítido** y **filtrado anisotrópico**, para videos más definidos y calles nítidas a lo lejos.
>
> Todos los detalles están en la [lista de cambios](CHANGELOG.md) (en inglés).

## Capturas

<p align="center">
  <img src="docs/images/clips/rooftop.webp" alt="Unos segundos de juego: Spider-Man cae en una azotea de noche, corre y trepa por un edificio de vidrio" width="720">
</p>
<p align="center"><sub>Unos segundos de juego en las primeras azoteas.</sub></p>

<table>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/city.jpg" alt="Spider-Man en una azotea al atardecer, con el HUD" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>La primera azotea, al atardecer</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-modes-es.jpg" alt="La primera página del menú antes del juego, dibujada con el arte del propio juego: el Modo Original, el juego tal como salió en Xbox, y el Modo Remaster, elegido, con modo foto, 54 logros, el botón del HUD, 16:9, más resolución y filtros"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-remaster-es.jpg" alt="La página Remaster del menú antes del juego: cada función del Modo Remaster con Sí o No, con más resolución desactivada"></td>
  </tr>
  <tr>
    <td align="center"><sub>Nuevo en la 0.5.0: Original o Remaster, elegido en cada arranque en un menú dibujado con el arte del propio juego</sub></td>
    <td align="center"><sub>Cada función Remaster activada o no por separado, aquí sin más resolución</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/photo-mode-es.jpg" alt="El modo foto: el juego detenido en una azotea vista desde una cámara libre, en sepia, con los controles en una barra abajo" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.5.0: el modo foto (− + L3), una cámara libre con zoom y filtros; Arriba oculta la barra</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/photo-filters-es.jpg" alt="La misma azotea con los seis filtros del modo foto: blanco y negro, sepia, cómic, vintage, noir y vívido" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Los seis filtros del modo foto</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/hud-styles-es.jpg" alt="La esquina del HUD en el juego con cada uno de sus ocho aspectos: Original, Juego 2002 con un retrato y una barra, Estilo 2002, 2004 PSP con arcos verdes, Estilo PSP 2004 con la salud en verde, E3 con un anillo plateado, HD, y HD con el anillo en rojo" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.5.0: los estilos de HUD, dibujados en cada arranque a partir del HUD de tu copia</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/achievement-unlocked-es.jpg" alt="Un aviso arriba en la pantalla: logro desbloqueado, Amigo de los niños, con el ícono de un globo"></td>
    <td width="50%"><img src="docs/images/screenshots/achievements-es.jpg" alt="La lista de logros del menú de depuración, cada uno con su ícono en pixel art, los desbloqueados a color con el día"></td>
  </tr>
  <tr>
    <td align="center"><sub>Nuevo en la 0.5.0: un logro desbloqueado</sub></td>
    <td align="center"><sub>Todos los logros, en el menú de depuración</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-comic.jpg" alt="La primera azotea a 720p en 4:3, con páginas de cómic a los lados: viñetas con tramas de puntos, un estallido, azoteas al atardecer, líneas de velocidad"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-skyline.jpg" alt="Lo mismo en 4:3 con Nueva York de noche a los lados: la luna, estrellas y edificios con ventanas encendidas"></td>
  </tr>
  <tr>
    <td align="center"><sub>Nuevo en la 0.5.0: 4:3 con páginas de cómic a los lados</sub></td>
    <td align="center"><sub>Nueva York de noche</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-newspaper.jpg" alt="Lo mismo en 4:3 con páginas de periódico en una mesa a los lados: la cabecera, titulares, columnas y una foto de las azoteas"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-interface.jpg" alt="Lo mismo en 4:3 en un marco con el estilo de la interfaz del juego: paneles azul marino y acero con esquinas cortadas y tornillos"></td>
  </tr>
  <tr>
    <td align="center"><sub>Páginas de periódico en una mesa</sub></td>
    <td align="center"><sub>Un marco con el estilo de la interfaz del juego</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/letterbox.jpg" alt="La imagen 16:9 del juego dentro de la 4:3, con bandas negras arriba y abajo, y el HUD en su sitio" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.5.0: 16:9 en 4:3, la imagen 16:9 con bandas para televisores 4:3, como el ajuste Letterbox de la propia Xbox</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/save-states-es.jpg" alt="El menú de depuración en español sobre el juego con sus filas de estados guardados: Ranura de estado 1 con el día en que se guardó, Guardar estado, Cargar estado elegido, y el mensaje Ranura 1 cargada"></td>
    <td width="50%"><img src="docs/images/screenshots/debug-menu.jpg" alt="El menú de depuración en inglés, PORT SETTINGS, con la fila Menu language elegida"></td>
  </tr>
  <tr>
    <td align="center"><sub>Nuevo en la 0.5.0: estados guardados en el menú de depuración, cinco ranuras aparte de las partidas del juego</sub></td>
    <td align="center"><sub>Los menús del port en seis idiomas: aquí el menú de depuración en inglés</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-graphics-es.jpg" alt="El menú antes del juego, con el estilo del menú de pausa del juego: la página Gráficos con la API gráfica, deko3d, y los ajustes de imagen del Modo Remaster"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-performance-es.jpg" alt="La página Rendimiento del mismo menú: overclock desactivado, la CPU, la GPU y la memoria con los relojes de la consola"></td>
  </tr>
  <tr>
    <td align="center"><sub>La página Gráficos del menú: deko3d y la imagen</sub></td>
    <td align="center"><sub>Sin overclock a menos que elijas uno</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-screen-es.jpg" alt="La página Pantalla y HUD del menú antes del juego, con el estilo del HUD E3: la vista previa muestra el HUD de cerca, un anillo plateado con el emblema de la araña dentro"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-screen.jpg" alt="La misma página en inglés, con la Pantalla en 4:3 con páginas de cómic: la vista previa muestra toda la pantalla de la Switch con páginas de cómic a los lados"></td>
  </tr>
  <tr>
    <td align="center"><sub>Los estilos de HUD, con vista previa de cerca</sub></td>
    <td align="center"><sub>Los lados y la forma de la pantalla (aquí en inglés)</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/wide.jpg" alt="La primera azotea con la imagen 16:9 propia del juego a 720p, con el HUD en 4:3" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.2.0: la cámara 16:9 propia del juego, a 720p. Más ciudad a los lados, el HUD conserva su forma</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-blur.jpg" alt="El juego a 720p en 4:3 con la imagen desenfocada a los lados"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-web.jpg" alt="El menú de controles de balanceo en 4:3 con una telaraña a los lados"></td>
  </tr>
  <tr>
    <td align="center"><sub>4:3 con la imagen desenfocada a los lados</sub></td>
    <td align="center"><sub>4:3 con una telaraña a los lados</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-suit.jpg" alt="La primera azotea a 720p en 4:3, con la telaraña con los colores del traje a los lados" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.2.2: 4:3 con la telaraña con los colores del traje a los lados</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-tv.jpg" alt="La primera azotea en 4:3 dentro de un televisor CRT antiguo: un mueble de madera, un altavoz a la izquierda, perillas a la derecha, la imagen con esquinas redondeadas y líneas de barrido" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.3.0: 4:3 en un televisor CRT de los 70</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-tv2000.jpg" alt="La primera azotea en 4:3 dentro de un televisor CRT de los 2000: plástico plateado, rejillas de altavoz a los dos lados, un botón de encendido, botones pequeños y entradas A/V amarilla, blanca y roja a la derecha" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Nuevo en la 0.3.1: 4:3 en un televisor CRT de los 2000</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/title.jpg" alt="La pantalla de título, PRESS START TO BEGIN"></td>
    <td width="50%"><img src="docs/images/screenshots/title-es.jpg" alt="La pantalla de título en español, PRESIONAR START PARA EMPEZAR"></td>
  </tr>
  <tr>
    <td align="center"><sub>La pantalla de título</sub></td>
    <td align="center"><sub>La misma con la consola en español</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/menu.jpg" alt="El menú del control del balanceo"></td>
    <td width="50%"><img src="docs/images/screenshots/debug-menu-es.jpg" alt="El menú de depuración del port sobre el juego, AJUSTES DEL PORT, con el contador de imágenes por segundo"></td>
  </tr>
  <tr>
    <td align="center"><sub>Eligiendo el control del balanceo</sub></td>
    <td align="center"><sub>El menú de depuración (ZL + ZR + −) y el contador; los números son un ejemplo</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/start.jpg" alt="La pantalla de arranque del port: SPIDER-MAN 2, Looking for the game..., la versión y los botones del menú de depuración y para salir"></td>
    <td width="50%"><img src="docs/images/screenshots/not-found.jpg" alt="El port explicando qué poner en la carpeta del juego"></td>
  </tr>
  <tr>
    <td align="center"><sub>La pantalla de arranque del port, mientras busca tu copia</sub></td>
    <td align="center"><sub>Si no encuentra una copia que sirva, dice qué poner y dónde</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="switch/icon.jpg" alt="El ícono del port: la máscara de Spider-Man con el logo de Spider-Man 2" width="160"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>El ícono del port en el Homebrew Menu</sub></td>
  </tr>
</table>

## Características

- **El código real del juego, recompilado, no emulado.** Las 26.876 funciones del código x86 del juego se
  traducen a C++ de antemano y se compilan para el procesador ARM de la Switch. El kernel de la Xbox,
  Direct3D 8, DirectSound y los controles se reconstruyen como código nativo de Switch
  ([cómo funciona](#cómo-funciona)).
- **Lo dibuja la GPU de la Switch.** Lo que el juego dibuja con Direct3D 8 va al chip gráfico de la Switch con
  OpenGL: sus programas de vértices y combinadores de píxeles se traducen a shaders, y sus texturas se decodifican una
  vez y se guardan, en un hilo de renderizado junto al del juego. deko3d, la API gráfica propia de la consola, queda
  para probar (experimental): si un arranque con ella se detiene pronto, el siguiente usa OpenGL solo.
- **A 480p, 720p o 1080p.** Todas las superficies que dibuja el juego se agrandan por igual, así que toda la
  imagen es más nítida, videos incluidos, con escalado más nítido y filtrado anisotrópico si quieres.
- **Pantalla completa sin estirar.** La cámara 16:9 oculta del propio juego: la vista amplia muestra más ciudad a
  los lados, con el HUD y los menús en 4:3; la vista cercana muestra a Spider-Man y la ciudad un tercio más grandes,
  con un HUD un décimo más grande. Las cinemáticas llenan el ancho. O deja el 4:3, con los lados negros, desenfocados, con telaraña o con los colores del traje, en un televisor CRT de los 2000 o de los 70, entre páginas de cómic, la ciudad de noche, páginas de periódico o un marco con la interfaz del propio juego. Para un televisor 4:3, la imagen 16:9 también puede ir con bandas dentro de la 4:3.
- **[Estilos de HUD](#estilos-de-hud)**: el HUD del juego con el aspecto de los packs de HUD hechos para él (el del
  juego de 2002, el del juego de PSP de 2004, el de la versión del E3, un redibujado HD), creado al arrancar a partir
  del HUD de tu propia copia, con una vista previa en el menú antes del juego.
- **[Estados guardados](#estados-guardados)** en el menú de depuración: cinco ranuras que devuelven a Spider-Man
  adonde guardaste, mirando hacia el mismo lado, sin tocar las partidas del juego.
- **[Original o Remaster, en cada arranque](#antes-de-que-empiece-el-juego).** Un menú dibujado con el arte del
  propio juego (la imagen de su menú principal, los marcos de su menú de pausa, sus fuentes y sus íconos de botones,
  leídos de tu copia) pregunta cómo jugar: el juego tal como salió en Xbox, o con todo lo que añade el port, cada
  novedad activada o no por separado en la página Remaster. Ahí también: el archivo del juego, la API gráfica, el
  overclock, tus logros y todos los demás ajustes, con una vista previa de la pantalla y del HUD.
- **Vibración** en los Joy-Con y el Pro Controller, con la fuerza que elijas, y nunca se queda encendida.
- **[Modo foto](#modo-foto)** (**−** + **L3**): el juego se detiene y una cámara libre recorre la escena, con zoom y
  seis filtros; el HUD y la ayuda del port se ocultan para una foto limpia, y el botón de captura de la Switch la
  guarda.
- **Oculta el HUD** (**−** + **R3**) cuando quieras, para ver la ciudad limpia; la elección se guarda.
- **[Logros](#logros)**: los 40 premios del juego y 14 del propio port, cada uno con su ícono en pixel art. Un aviso
  muestra cada uno al desbloquearse, y el menú de depuración los lista todos, con el día en que se desbloqueó cada
  uno o cuánto le falta.
- **Tu copia en el formato que tengas.** La edición de EE. UU., o la europea en francés, alemán y español. Una
  imagen de disco (`.iso` o `.xiso`, una XISO recortada o un volcado completo del disco), las imágenes comprimidas `.cci` (Cerbios) y `.cso` (StellarOS) que hace
  Repackinator, cualquiera de ellas dividida en partes para una tarjeta FAT32, o los archivos del disco.
- **Se instala desde tu móvil.** La [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/)
  desbloquea el port con tu propia copia en tu navegador y te da la carpeta para la tarjeta SD, de la versión más
  reciente o de cualquier anterior. O compílalo a
  partir de tu copia en un computador: en Windows `build-windows.cmd` prepara todo lo que necesita y te pide tu
  juego; en Linux es un solo comando.
- **En tu idioma.** El juego toma el idioma de la consola: menús y subtítulos en inglés, español, francés,
  alemán o italiano, con los textos que trae cualquier disco. Las voces son las de tu copia (en inglés en el disco
  de EE. UU.; en francés, alemán y español, o en italiano, en los europeos), en su propio idioma si quieres. Los
  menús del propio port están en inglés, español, francés, alemán, italiano y portugués, y cambian al momento.
- **Un menú de depuración** (**ZL + ZR + −**) con la resolución, la forma de la pantalla, la vibración, un
  contador de imágenes por segundo, los relojes de CPU, GPU y memoria de la Switch (los de la consola de fábrica:
  el port solo hace overclock si lo eliges, y solo a velocidades que usan los perfiles de Nintendo, devueltas en el
  menú HOME y al salir), el idioma y las voces, el volumen y el renderizador. Se guarda en `settings.ini`, el mismo
  del menú antes del juego.
- **Dice qué está mal.** Falta la carpeta data, hay un archivo comprimido que extraer, una imagen de Xbox
  360, otra edición del juego: la pantalla lo explica con palabras sencillas.
- **Pensado para las pruebas.** El registro llega a la tarjeta SD varias veces por segundo, así que
  sobrevive a una consola congelada, y una línea de estado cada 2 segundos dice qué está haciendo cada hilo
  del juego. Los cierres inesperados dejan un informe. La pantalla de arranque también puede mostrar las
  últimas líneas del registro (el registro de arranque del menú de depuración).
- **Tus partidas en una carpeta**, `save/`, aparte de la caché: se respaldan copiando una sola carpeta, y se
  conservan entre actualizaciones, con una copia en `sdmc:/config/SpiderMan2Xbox/save/` que vuelve sola si alguna
  vez se reemplaza la carpeta.
- **Controles asignados por posición**, para que los botones que muestra el juego estén donde tus dedos
  los esperan, o por letra (A es A, B es B) si prefieres la disposición de la Switch. En las dos, los iconos de
  botones del juego muestran el botón de la Switch que hay que pulsar (desde la 0.5.1).
- **Una página de controles** (desde la 0.5.1): en la pantalla de pausa, **−** muestra todos los controles y las
  combinaciones del port.
- **Actualizaciones desde el port** (desde la 0.4.0): Update, en el menú de depuración, descarga la versión más
  reciente desde GitHub y la instala. Es la única vez que el port usa internet, y solo para llegar a GitHub.

## Qué necesitas

| | Qué |
|---|---|
| **Consola** | Una Nintendo Switch, Switch OLED o Switch Lite con [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere) y el Homebrew Menu. Usa emuMMC y guarda una copia de seguridad de tu tarjeta SD. |
| **Juego** | Tu propio *Spider-Man 2* para la **Xbox original**, la edición cuyo `default.xbe` tiene el SHA-1 `853bcb253c5baea2d7e2d9b59e5888b4c87bb402` (ID de título `4156002B`, versión 4). Como imagen de disco o como los archivos del disco, unos 1,7 GB. `build.sh` lo comprueba por ti. |
| **Móvil o computador** | Cualquier dispositivo con un navegador reciente (Android, Windows, macOS, Linux; iPhone sin probar) para la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/), y una forma de copiar archivos a la tarjeta SD. O, para compilar el port tú mismo: Windows 10/11 (el compilador prepara solo WSL) o Linux, unos 2 GB de espacio y de 10 a 30 minutos. |
| **Tarjeta SD** | Unos 2 GB libres. FAT32 o exFAT (en FAT32, una imagen de disco de más de 4 GB tiene que ir dividida). |

## Cómo instalar

> [!TIP]
> **¿Nuevo en el homebrew de Switch?** Primero prepara tu consola con firmware personalizado (Atmosphère)
> y el Homebrew Menu: la guía de la comunidad [switch.hacks.guide](https://switch.hacks.guide/) lo explica
> paso a paso (en inglés). ¿No sabes qué significan XBE, XISO, CCI o WSL? Mira el [glosario](docs/INSTALL.es.md#glosario).

<img src="docs/images/install-steps.es.png" alt="La instalación en 4 pasos: abre la página de instalación, elige tu juego para desbloquear el port y descarga el zip de la SD, cópialo con tu juego a la tarjeta SD, abre con R + cualquier juego" width="100%">

1. **Ten tu juego como archivos.** Una imagen de tu propio disco, o los archivos del disco. Las unidades de
   DVD de PC no leen los discos de la Xbox original: [cómo conseguirlos](docs/INSTALL.es.md#cómo-conseguir-tu-juego).
2. **Abre la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/)** en tu móvil o computador, elige tu juego (la imagen de
   disco, todas sus partes si está dividida, o solo su `default.xbe`), deja elegida la versión más reciente (o
   elige otra) y descarga **`SpiderMan2Xbox-SD.zip`**. Tu
   juego no se sube a ningún sitio: la página desbloquea el port con él en tu navegador, en unos segundos.
3. **Copia a la tarjeta SD.** Copia la carpeta `switch` del zip a la raíz de tu tarjeta SD y pon tu juego (la
   imagen de disco, o `default.xbe` y la carpeta `data`) en `switch/SpiderMan2Xbox/game/`.
4. **Juega.** Mantén **R** mientras abres cualquier juego para entrar al Homebrew Menu, y elige
   **Spider-Man 2 (Xbox)**.

<details>
<summary><b>O compila el port en tu computador</b></summary>

Descarga `SpiderMan2-2004-NX-<versión>.zip` de la página de [Releases](../../releases) (en **Assets**) y
descomprímelo. Luego:
- **En Windows:** haz doble clic en **`build-windows.cmd`** y elige tu juego. La primera vez prepara WSL y
  las herramientas solo ([paso a paso](docs/INSTALL.es.md#en-windows)).
- **En Linux:** ejecuta, en la carpeta, indicando dónde está tu juego (en Ubuntu o Debian instala sus
  herramientas la primera vez):
  ```sh
  bash build.sh --copy-game "/ruta/a/Spider-Man 2.iso"
  ```

En los dos casos tarda de 10 a 30 minutos, más unos 10 la primera vez, y crea una carpeta con el port y tu juego
dentro (`SD card` en Windows, `out/sd` en Linux): copia su carpeta `switch` a la raíz de tu tarjeta SD.
</details>

> [!WARNING]
> Abre siempre el Homebrew Menu con **R + un juego** (title takeover). Desde el Álbum, el homebrew solo
> recibe unos 440 MB de memoria, y el juego necesita unos 1,3 GB.

<details>
<summary><b>Así queda la carpeta en la tarjeta SD</b></summary>

```
sd:/switch/SpiderMan2Xbox/
├── SpiderMan2Xbox.nro    el port, desbloqueado o compilado con tu juego (nunca lo compartas: contiene código hecho a partir del juego)
├── README.txt            la guía para jugar (en inglés)
├── game/                 TU juego, una de estas dos cosas:
│   ├── Spider-Man 2.iso      una imagen de disco (.iso .xiso .cci .cso), o todas las partes de una dividida
│   └── default.xbe, data/    o los archivos del disco
├── save/                 TUS partidas: haz copias de esta carpeta
│   ├── progress/             las partidas del juego (el E:\UDATA de la Xbox para este juego)
│   └── data/                 lo que el juego guarda para sí en el disco duro de la Xbox (E:\TDATA)
├── cache/                el resto del disco duro de la Xbox y la lista de shaders: se puede borrar
├── logs/                 sm2_NNN.log y crash.txt: adjúntalos al reportar un error
└── settings.ini          los ajustes del menú de depuración (bórralo para volver a los recomendados)
```

</details>

La [guía de instalación completa](docs/INSTALL.es.md) explica cómo conseguir tu juego, la página de instalación,
cómo compilar en Windows con WSL, cómo actualizar y la [solución de problemas](docs/INSTALL.es.md#solución-de-problemas).

### Actualizar

Desde la 0.4.0, lo más fácil es dentro del port: abre el [menú de depuración](#menú-de-depuración) (**ZL + ZR + −**),
ve a **Actualizar** y pulsa **A**; cuando encuentra una versión más nueva, **A** la instala y **A** otra vez reinicia el
port con ella. Necesita la consola conectada a internet.

Si no, o para conseguir la 0.4.0 misma, abre otra vez la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/) (siempre tiene la versión más nueva, y todas las anteriores en su menú de versiones) y copia la carpeta
`switch` del zip nuevo encima de la vieja, o compila la versión nueva y copia su carpeta `out/sd/switch`. Tus
carpetas `game/` y `save/` se quedan como están. ¿Vienes de una versión anterior a la 0.1.0, que lo guardaba todo
en `hdd/`? En el primer arranque tus partidas pasan solas a `save/` y el resto de `hdd/` se convierte en `cache/`.

¿Quieres volver a una versión anterior? Elígela en el menú de versiones de la página y copia la carpeta `switch` de
su zip encima de la misma forma. Antes de la 0.2.3 las partidas guardadas no cargan, así que primero haz una copia
de `save/`. Las pruebas tempranas 0.0.8 a 0.0.10 van en una carpeta propia, `switch/SpiderMan2Xbox-<versión>`, con
tu juego copiado también en su `game/`, para que nunca toquen tus partidas.

## Antes de que empiece el juego

Cada vez que arranca, cuando ya encontró tu juego, el port muestra un menú propio, dibujado con el arte del
propio juego leído de tu copia: la imagen y el marco de su menú principal en la primera página, los de su menú de
pausa en los ajustes, sus fuentes y sus íconos de botones. Nada de eso viene con el port.

La primera página pregunta cómo jugar:

| Modo | Qué tienes |
|---|---|
| **Modo Original** | El juego tal como salió en Xbox: 480p, 4:3 con lados negros, escalado suave, sin filtro CRT, filtrado de texturas estándar, el HUD siempre visible, las voces que le daría la Xbox. El modo foto, el botón del HUD y los logros están desactivados, y **−** llega directo al juego. Tus ajustes del Modo Remaster se guardan intactos para la próxima vez. |
| **Modo Remaster** | Todo lo que añade el port: el [modo foto](#modo-foto), el botón del HUD, los [logros](#logros), 720p o 1080p, 16:9, los lados del 4:3, el filtro CRT, el escalado nítido, el filtrado anisotrópico, las voces en otro idioma. Cada una se puede desactivar por separado en la página **Remaster**: el Modo Remaster sin modo foto, por ejemplo, o con todo desactivado menos los logros. |

**Arriba/Abajo** elige uno, **A** (la A del juego: el botón de abajo con la distribución Xbox) o **+** lo empieza,
**Y** abre los ajustes, y también funciona la pantalla táctil. El menú empieza en el modo que elegiste la última
vez. Mantén **+ y −** para salir.

Los ajustes son páginas como las del menú de pausa: **L** y **R** (o **ZL** y **ZR**) pasan de una a otra,
**Izquierda/Derecha** cambian un ajuste, **B** vuelve a la primera página.

| Página | Qué tiene |
|---|---|
| Archivo | Cada copia del juego que encontró el port, con su formato (carpeta, ISO, XISO, CCI, CSO, en partes): la marcada es la que arranca. Los archivos de ahí que no sirven aparecen con el motivo. |
| Remaster | Cada función del Modo Remaster, **Sí** o **No**: modo foto, botón del HUD, logros, estilos del HUD, más resolución, 16:9 y los lados 4:3, 16:9 en 4:3, escalado nítido, filtro CRT, filtrado de texturas, voces en otros idiomas y la página de controles. Una desactivada queda como en el Modo Original y las demás siguen: sin modo foto, **−** y **L3** no hacen nada; sin el botón del HUD, el HUD siempre se ve; sin logros, no se desbloquea ninguno (los que tienes se guardan); sin más resolución, 480p; y así con las demás. Sus ajustes en las otras páginas se guardan para cuando se active de nuevo y, mientras está desactivada, se muestran bloqueados con los de Xbox. Con el modo foto y el botón del HUD desactivados, **−** va directo al juego. |
| Gráficos | La API gráfica: OpenGL (la predeterminada), deko3d (experimental: cerró el port en su primer arranque en una Switch Lite) o la CPU para pruebas. Luego la imagen del Modo Remaster: resolución, escalado, filtrado de texturas. Y el contador de FPS. |
| Pantalla y HUD | La pantalla del Modo Remaster: su forma y sus lados, la imagen 16:9 con bandas dentro de una 4:3, el filtro CRT, el HUD y su estilo. Al lado, una vista previa de la pantalla de la Switch tal como la dejan esos ajustes, dibujada con el arte de tu copia: los lados como los dibuja el renderizador, la imagen con bandas o a lo ancho, las líneas de barrido, el tubo del televisor; en las filas del HUD, la esquina del HUD de cerca, con el estilo elegido. |
| Rendimiento | El overclock: **Desactivado** (los relojes de la consola, lo predeterminado), **Recomendado** (un overclock medio: CPU a 1581 MHz, GPU a 614,4 MHz, 768 MHz en el dock, la memoria de la consola) o **Personalizado**, cada reloj por su cuenta. Funciona igual con deko3d, OpenGL y el renderizador de CPU. Y el hilo de render. |
| Logros | Los 54 con sus íconos, el día en que se desbloqueó cada uno o cuánto le falta. Se desbloquean al jugar en Modo Remaster. |
| Opciones | Idioma, idioma de los menús del port, voces, vibración, botones, volumen, registro de inicio, y volver a los ajustes recomendados. |

Son los ajustes del menú de depuración, en el mismo `settings.ini`: un cambio en uno se ve en el otro. El
[menú de depuración](#menú-de-depuración) sigue abriéndose en el juego, en los dos modos; en Modo Original muestra los
ajustes del Modo Remaster sin cambiarlos, y un ajuste cuya función Remaster está desactivada dice "desactivado" y
muestra el de Xbox. Las funciones Remaster en sí solo están en el menú antes del juego. Si no se puede leer el arte del juego de tu copia, el mismo menú se dibuja
con la fuente de la consola.

## Controles

Los botones están asignados por **posición**, así que el botón que pide el juego está donde está en el control de la
Xbox, y desde la 0.5.1 los iconos de botones del juego muestran el botón de la Switch que hay que pulsar (su A muestra
**B**, sus gatillos **ZL** y **ZR**, su Start y su Back **+** y **−**):

| Xbox | Switch | | Xbox | Switch |
|---|---|---|---|---|
| A (abajo) | **B** | | Gatillo izquierdo / derecho | **ZL** / **ZR** |
| B (derecha) | **A** | | Botón blanco / negro | **L** / **R** |
| X (izquierda) | **Y** | | Start / Back | **+** / **−** |
| Y (arriba) | **X** | | Palancas, cruceta | lo mismo |

¿Prefieres las letras de la Switch? El ajuste **Botones** (en la página Opciones del menú antes del juego, o en el
[menú de depuración](#menú-de-depuración)) tiene una **Distribución Switch**: la A del juego es la A de la Switch, la
B es la B, la X es la X y la Y es la Y, y los iconos la siguen.

En el Modo Remaster, **−** en la pantalla de pausa abre una página con todo esto: los controles del juego, las
combinaciones del port y las del modo foto; **−**, **+** o **B** la cierran.

Mantén **−** y pulsa **R3** (hundir la palanca derecha) para ocultar o mostrar el HUD; mantén **−** y pulsa **L3**
para el [modo foto](#modo-foto). Una pulsación corta de **−** sola le sigue llegando al juego.

Mantén **+ y −** a la vez durante un segundo para salir. Mantén **ZL + ZR** y pulsa **−** para el
[menú de depuración](#menú-de-depuración) del port.

Para saber de dónde viene un problema, mantén uno de estos mientras arranca el port: **L** quita el sonido,
**ZL** dibuja con OpenGL cuando está elegido deko3d, **R** usa el renderizador antiguo por CPU (una imagen fija cada pocos
segundos, sin el chip gráfico), **ZR** deja el trabajo gráfico en el propio hilo del juego (sin hilo de
renderizado). Valen solo para ese arranque. Si pruebas deko3d y la imagen se ve mal, arranca una vez manteniendo
**ZL** y vuelve a poner **Renderizador** en OpenGL (y por favor [cuéntanos](#se-buscan-testers)).

## Modo foto

Mantén **−** y pulsa **L3** mientras juegas (no en menús, cinemáticas ni cargas): el juego se detiene donde está, el
HUD se oculta y una cámara libre toma el control. Una barra abajo muestra los controles:

| Control | Qué hace |
|---|---|
| Palanca izquierda | Mueve la cámara |
| Palanca derecha | Mira alrededor |
| **ZL** / **ZR** | Bajar / subir |
| **L** / **R** | Alejar / acercar el zoom (hasta 4x) |
| Cruceta izquierda / derecha | El filtro: ninguno, blanco y negro, sepia, cómic, vintage, noir, vívido |
| Cruceta arriba | Oculta o muestra la barra, para una foto limpia |
| **R3** | La cámara de vuelta a donde empezó |
| **+**, o **−** + **L3** | Volver al juego |
| Botón de captura | Guarda la foto en el álbum de la consola |

La cámara se queda a unos 20 metros como mucho de donde se abrió el modo foto, porque el juego solo tiene cargada la
ciudad alrededor de su propia cámara. Abrir el modo foto y probar todos los filtros desbloquean dos logros del port.

## Logros

Los 40 premios del propio juego (los Awards de su menú de pausa: todas las pizzas entregadas, todas las fichas
encontradas, 25 globos devueltos, los jefes vencidos, los rangos de puntos de héroe...) se vuelven logros en el
momento en que el juego los da, y el port añade 14 propios, de las estadísticas del juego y del modo foto: 1.000
balanceos con la telaraña, 1.000 saltos, un combo de 20 golpes, 10 enemigos inconscientes colgados de las farolas,
balancearse colgado de un helicóptero, 100 balas esquivadas, 10 caídas al agua, 100 choques con peatones, 10 pizzas
entregadas, 1.000 enemigos derrotados, el 50% y el 100% del juego, el modo foto y sus filtros. Cada uno tiene su
propio ícono en pixel art.

Un aviso arriba en la pantalla muestra cada uno al desbloquearse, en el idioma del juego (en español cuando el texto
del juego está en español; si no, en inglés). La fila **Achievements** del menú de depuración los lista todos: los
desbloqueados a color con el día, los demás en gris con cuánto les falta. Se guardan en
`sdmc:/config/SpiderMan2Xbox/achievements.txt`, para todas las partidas de la consola; cargar una partida que ya
tiene premios los desbloquea de una vez, con un solo aviso.

## Estilos de HUD

En Modo Remaster, el HUD puede tomar el aspecto de los packs de HUD hechos para el juego (como los ofrece SM2
Enhanced). Se crean en cada arranque a partir de la textura del HUD de tu propia copia, así que nada del arte del
juego viene con el port, y el juego dibuja su HUD como siempre, con la textura en el estilo elegido. Elige uno en el
menú de depuración o en la página **Pantalla y HUD** del menú antes del juego, donde la vista previa lo muestra.

| Estilo | El aspecto |
|---|---|
| Original | El del propio juego. |
| Juego 2002 | El del juego de 2002: un retrato (el ícono de la máscara del juego, mitad azul) junto a una barra de telaraña, blanco y rojo planos. |
| Estilo 2002 | El anillo gris oscuro con la máscara dentro, un arco blanco más grueso y uno rojo más oscuro. |
| 2004 PSP | El del juego de PSP de 2004: la máscara grande en un anillo oscuro fino, un arco blanco fino, la salud en verde. |
| Estilo PSP 2004 | El anillo del juego con la máscara dentro, la salud en verde. |
| E3 | El de la versión del E3: un anillo plateado con el emblema de la araña dentro, un arco amarillo en su interior, la salud rojo salmón. |
| HD | El HUD del propio juego redibujado más limpio y nítido. |
| HD, color alternativo | El mismo con el anillo en rojo. |

## Estados guardados

El menú de depuración guarda y carga estados, como el port de Wind Waker HD: **Ranura de estado** elige una de cinco
ranuras, **Guardar estado** guarda dónde está Spider-Man, hacia dónde mira y la cámara, y **Cargar estado** lo
devuelve allí, y el juego sigue desde ese punto. Una ranura es un archivo pequeño en `states/`, junto al `.nro`
(`slot1.sm2s` a `slot5.sm2s`), con el día en que se hizo y el capítulo de la historia: nunca es una de las partidas
del juego, que no se tocan. Un estado se guarda y se carga solo mientras juegas (no en menús, cinemáticas ni cargas)
y se carga en el capítulo en que se hizo; la historia, tu progreso y las partidas del juego se quedan como están. El
menú dice qué pasó cada vez. Funciona en los dos modos.

¿Por qué no una copia de todo, como los estados de un emulador? El port corre el código del juego traducido al
procesador de la Switch, que guarda el estado del juego en los propios registros y pilas de la Switch mientras corre:
una copia de la memoria del juego no se podría volver a cargar en él con seguridad. Estos estados guardan lo que un
jugador quiere recuperar, dónde estaba Spider-Man, como los estados portátiles del port de Wind Waker HD guardan los
de Link.

## Menú de depuración

Mantén **ZL + ZR** y pulsa **−** (en cualquier orden) para abrirlo; lo mismo, **B** o **+** lo cierran.
**Arriba/Abajo** elige un ajuste, **Izquierda/Derecha** o **A** lo cambian, y también funciona la pantalla
táctil. Mientras está abierto, el juego no recibe los botones (pulsa **+** antes si quieres pausar el juego).
Los cambios se guardan al momento en `settings.ini`, junto al `.nro`. El menú se muestra en el idioma de los menús
(inglés, español, francés, alemán, italiano o portugués); aquí van sus nombres en español. La lista se desplaza cuando
no cabe en la pantalla; unas flechas a la derecha avisan si hay más arriba o abajo.

| Ajuste | Opciones | Qué hace |
|---|---|---|
| Modo | Original, Remaster | El modo de este arranque, elegido en el [menú antes del juego](#antes-de-que-empiece-el-juego). En Modo Original, las filas Voces, Resolución, Pantalla, 16:9 en 4:3, Escalado, Filtro CRT, Filtrado de texturas, HUD y Estilo del HUD muestran lo de la Xbox y no cambian, así tus ajustes del Modo Remaster se quedan como están. |
| Idioma de los menús | Auto, English, Español, Français, Deutsch, Italiano, Português | El idioma de este menú y del menú antes del juego, al momento. Auto sigue al ajuste Idioma cuando elige uno; si no, el idioma de la consola (también el portugués, que el juego no tiene). |
| Idioma | Auto, English, Español, Français, Deutsch, Italiano | Los menús y subtítulos del juego, en cualquiera de sus cinco idiomas con cualquier disco. Auto sigue a la consola; un idioma que el juego no tiene es inglés. Desde el siguiente arranque. |
| Voces | Auto, English, Español, Français, Deutsch, Italiano | El idioma en que hablan los personajes (la sincronía de labios lo sigue). Un disco solo trae las voces de su edición: el de EE. UU. en inglés, los europeos en francés, alemán y español, o en italiano; el menú dice cuáles tiene tu copia. Auto usa el idioma de los menús si tu copia tiene esas voces; si no, las de tu copia. Desde el siguiente arranque. |
| Resolución | 480p (la de la consola), 720p, 1080p (en el dock) | Con cuántos píxeles se dibujan el juego y sus videos. 720p llena la pantalla portátil píxel a píxel; 1080p, en el dock, se dibuja más grande y se reduce, con bordes más suaves (en modo portátil dibuja 720p, la de la pantalla). Más trabajo para la GPU, que el reloj Auto de la GPU sube. |
| Pantalla | 4:3 lados negros, desenfocados, telaraña, traje, TV CRT años 2000, TV CRT de los 70, páginas de cómic, ciudad de noche, periódico, interfaz del juego; 16:9 vista amplia, vista cercana | La imagen conserva su forma. 16:9 usa la cámara panorámica propia del juego: la vista amplia muestra más ciudad a los lados, con el HUD y los menús en 4:3 en el centro; la vista cercana muestra a Spider-Man y la ciudad un tercio más grandes (un poco menos arriba y abajo), con el HUD y los menús un décimo más grandes. En las dos, las cinemáticas con franjas de cine llenan el ancho. Los lados del 4:3 pueden ser negros, la imagen desenfocada, una telaraña, la telaraña con los colores del traje (rojo, azul y negro), un televisor CRT de los 2000 (plateado, altavoces estéreo, entradas A/V, tubo de pantalla plana) o uno de los 70 (mueble de madera con perillas y altavoz, la imagen con esquinas redondeadas y líneas de barrido). Nuevos en la 0.5.0: páginas de cómic (viñetas en tinta, colores planos impresos en puntos, líneas de velocidad, un impacto, azoteas al atardecer), la ciudad de noche (la luna, tres filas de edificios con ventanas encendidas, reflectores, el río), páginas de periódico en una mesa (la cabecera, titulares, columnas, una foto de las azoteas en semitono) y un marco con la interfaz del propio juego (el azul marino y el acero de sus menús, esquinas cortadas, detalles amarillos). |
| 16:9 en 4:3 | No, Vista amplia, Vista cercana | Para un televisor 4:3 que muestra el centro de la imagen de la Switch, como el ajuste Letterbox de la propia Xbox: la imagen 16:9 del juego dentro de la 4:3, negro arriba y abajo, nada estirado ni cortado, el HUD y los menús en su sitio (un décimo más grandes en la vista cercana). Funciona con cualquier Pantalla 4:3 (los lados se quedan), con el filtro CRT y el tubo del televisor, y con cualquier resolución. |
| Escalado | Suave, Nítido | Cómo se agrandan los videos y la imagen: Nítido conserva más detalle (Catmull-Rom), Suave es el aspecto más blando de una TV. |
| Filtro CRT | No, Suave, Fuerte | La imagen como en un televisor CRT antiguo, con cualquier Pantalla: líneas de barrido, las franjas roja, verde y azul de la pantalla, un brillo suave en las partes claras y los bordes más oscuros; Fuerte además curva el cristal. |
| Filtrado de texturas | Estándar, Anisotrópico 4x, 8x, 16x | Las calles y fachadas vistas de lado se ven nítidas a lo lejos. Mucho más trabajo para el chip gráfico en la ciudad: si bajan las imágenes por segundo, vuelve a Estándar. |
| Botones | Distribución Xbox, Distribución Switch | La distribución Xbox asigna los botones por posición, como en el control de la Xbox (la A del juego es el botón de abajo, la B de la Switch). La distribución Switch los asigna por letra: la A del juego es la A de la Switch, la B es la B, la X es la X y la Y es la Y. En las dos, los iconos de botones del juego muestran el botón de la Switch. |
| HUD | Visible, Oculto | El HUD del juego mientras juegas: la salud, el mapa, las indicaciones y los mensajes del juego. **−** + **R3** lo cambia mientras juegas. |
| Estilo del HUD | Original, Juego 2002, Estilo 2002, 2004 PSP, Estilo PSP 2004, E3, HD, HD color alternativo | El aspecto del HUD, al momento: ver [estilos de HUD](#estilos-de-hud). |
| Vibración | No, Baja, Media, Alta | La vibración del juego en los Joy-Con o un Pro Controller (la Switch Lite no tiene motor propio). Si el juego deja una vibración encendida, se apaga a los 2 segundos, y no vibra con el menú abierto ni en el menú HOME. |
| Reloj de la CPU | Auto (1581 MHz), De serie (1020 MHz), 1224, 1428, 1581, 1785 MHz | El código traducido del juego y el controlador gráfico corren en la CPU. De serie, el de la consola, a menos que elijas otro; Auto, el overclock recomendado, la deja en 1581 MHz mientras corre el juego. |
| Reloj de la GPU | Auto, De serie, 307,2, 384, 460,8, 614,4, 768 MHz | El chip gráfico. Auto es 614,4 MHz en modo portátil (460,8 MHz es lo más alto que usa Nintendo ahí) y 768 MHz en el dock. |
| Reloj de la memoria | Auto (el de la consola), De serie, 1331,2, 1600 MHz | 1600 MHz es el reloj de memoria en el dock; Nintendo también lo usa en modo portátil. Auto deja el de la consola. |
| Contador de FPS | No, FPS, Completo | Arriba a la izquierda. Completo añade el tiempo de cada imagen, las llamadas de dibujo, los relojes y la memoria. |
| Volumen | 100% a 25%, No | El sonido del juego, antes del volumen de la consola. |
| Renderizador | OpenGL, deko3d, CPU | OpenGL, el predeterminado, es el renderizador de la 0.4.1 y anteriores. deko3d es la API gráfica propia de la Switch, con menos trabajo para la CPU, y experimental: en una Switch Lite su primer arranque cerró el port. Si un arranque con él se detiene en su primer minuto (un cierre o un congelamiento), el siguiente arranque usa OpenGL hasta que vuelvas a elegir deko3d. CPU es muchas veces más lento, solo para saber si un fallo de la imagen viene de la GPU. Desde el siguiente arranque. |
| Hilo de render | Sí, No | El trabajo gráfico en un núcleo propio (el sonido tiene un tercero). Desde el siguiente arranque. |
| Registro de inicio | No, Sí | Las últimas líneas del registro en la pantalla de arranque mientras carga el juego, para una foto si no arranca. Desde el siguiente arranque. |
| Ranura de estado | 1 a 5 | La ranura de los estados guardados, con el día y la hora en que se guardó; su ayuda dice el capítulo de la historia. |
| Guardar estado | A | Guarda dónde está Spider-Man ahora en la ranura elegida, sobre lo que tuviera. Ver [estados guardados](#estados-guardados). |
| Cargar estado | A | Devuelve a Spider-Man adonde se guardó la ranura elegida. |
| Logros | A: la lista | Todos los logros con su ícono: los desbloqueados a color con el día, los demás con cuánto les falta. **Arriba/Abajo** desplazan, **Izquierda/Derecha** una página, **B** vuelve. |
| Actualizar | A: buscar, instalar, reiniciar | Pregunta a GitHub por la versión más reciente. Una más nueva se descarga desde su release (cuenta entre las descargas de la release), se desbloquea aquí con el `default.xbe` de tu juego como lo hace la página de instalación, y reemplaza el `.nro` (el viejo se guarda como `SpiderMan2Xbox.nro.old`); A otra vez reinicia el port con ella. Tus partidas y ajustes se quedan. Necesita internet. |

Los relojes solo ofrecen velocidades que usan los perfiles de rendimiento de Nintendo. Los de la consola
vuelven mientras el port está en el menú HOME y al cerrarlo, y el port vuelve a poner los tuyos después de
conectar al dock o del modo reposo. "Restaurar los ajustes recomendados" deja todo como al principio (el idioma de la
consola, voces en Auto, 480p, 4:3 con lados negros, escalado suave, filtrado estándar, vibración media, la disposición de botones de la Xbox, el HUD
visible, los relojes de la consola, sin contador, volumen completo, OpenGL en su propio hilo, el HUD original, sin
bandas 16:9); el idioma de los menús, el modo, el archivo del juego y la ranura de estado se quedan. Los ajustes de imagen, los relojes y la
vibración cambian al momento, mientras juegas. El port no hace overclock a menos que lo elijas: los relojes Auto (el
menú antes del juego los llama overclock Recomendado, medio desde la 0.5.1: CPU a 1581 MHz, GPU a 614,4 MHz) le dan al
juego más velocidad a cambio de más calor y batería.

## Estado

> [!NOTE]
> **Jugable.** Jugado en una Switch Lite en modo portátil. Como con cualquier homebrew, haz una copia de
> seguridad de tu tarjeta SD y usa emuMMC.

| Parte | Estado |
|---|---|
| El código del juego en el procesador de la Switch | ✅ Recompilado y compilado; funciona en una Switch Lite |
| Leer tu copia: imágenes de disco y archivos | ✅ Todos los formatos comprobados byte a byte contra los archivos extraídos, en PC y en ARM |
| Jugar en una Switch | ✅ Jugado en una Switch Lite, en modo portátil |
| Velocidad | 🧪 La 0.1.0 iba fluida en una Switch Lite a 480p; se reportó que la 0.2.0 y la 0.2.1 iban lentas, sobre todo en 16:9, donde sus registros muestran al juego esperando a la tarjeta SD. La 0.2.2 quita las escrituras en la tarjeta del 16:9 y la 0.2.3 saca de los hilos del juego toda escritura en la tarjeta (los relojes Auto, un 16:9 y una resolución más ligeros llegaron en la 0.2.1); en 4:3 a 720p la 0.2.1 de un tester se mantuvo en 30 imágenes por segundo. Se reportó que la 0.3.0 iba mucho más lenta: su registro muestra 28–30 imágenes por segundo entre pausas largas mientras se preparaban shaders, porque su lista de shaders se había descartado; la 0.3.1 conserva la lista y quita una medición de la GPU en cada imagen: falta confirmarlo en una consola |
| Imagen | ✅ OpenGL, el predeterminado: imagen por imagen, también en una Switch Lite. 🧪 deko3d (experimental, se elige en los menús): su primer arranque cerró el port en una Switch Lite; el siguiente arranque vuelve solo a OpenGL |
| Iconos de botones, página de controles | 🧪 Nuevo en la 0.5.1: probado en un computador con el juego de EE. UU.; aún no en una consola |
| Modo foto, botón del HUD, logros | 🧪 Nuevo en la 0.5.0: probado en un computador con el juego de EE. UU.; aún no en una consola |
| Estilos de HUD, 16:9 en 4:3, los lados 4:3 nuevos, estados guardados, los seis idiomas de los menús, los interruptores de la página Remaster | 🧪 Nuevo en la 0.5.0: probado en un computador con el juego de EE. UU. (cada estilo de HUD en la ciudad, un estado guardado y cargado en una azotea, los interruptores desactivados en plena partida); aún no en una consola |
| 720p, 1080p, 16:9 | 🧪 Nuevo en la 0.2.0, más ligero en la 0.2.1, el mapa en 16:9 bien en la 0.3.0, el minimapa, las cinemáticas y la vista cercana en la 0.4.0; falta medir qué tan rápido va en una consola |
| Actualizaciones desde el port | 🧪 Nuevo en la 0.4.0: comprobado contra GitHub y con archivos bloqueados en un computador; aún no se ha probado en una consola |
| Página de instalación | ✅ Nueva en la 0.3.0: desbloquea el port en el navegador, comprobada con todos los formatos de imagen de disco y con imágenes divididas; todas las versiones de la 0.0.8 a la 0.3.1 en su menú |
| Vibración | 🧪 Nuevo en la 0.2.0: necesita Joy-Con o un Pro Controller; aún no se ha probado en una consola |
| Menús, cinemáticas, la ciudad | ✅ En una Switch Lite |
| Sonido | ✅ Música, efectos de sonido y voces, en una Switch Lite |
| Controles | ✅ Asignados por posición; por letra con la disposición de la Switch (nuevo en la 0.4.0) |
| En el dock (TV) | 🧪 Todavía no se ha probado en una consola |
| Partidas | ✅ Guardar y cargar funcionan desde la 0.2.3 (antes, las partidas se guardaban pero nunca cargaban); en `save/` en la tarjeta SD, con una copia en `sdmc:/config/SpiderMan2Xbox/save/` |
| Idioma | ✅ El de la consola: textos en inglés, español, francés, alemán o italiano (el italiano bien desde la 0.4.0); las voces que tenga tu copia, en su propio idioma desde la 0.4.0 |
| Otras ediciones | 🧪 El disco europeo en francés, alemán y español funciona desde la 0.4.1 (un parche lo convierte en el `default.xbe` de EE. UU.): sus voces, sus películas y todos los idiomas de texto, probado en un computador, todavía no en una consola. Los discos europeos en inglés y en italiano: todavía sin probar (ayuda un issue con el SHA-1 de su `default.xbe`) |
| Menú de depuración, contador | ✅ En una Switch Lite; los relojes solo ofrecen velocidades que usan los perfiles de Nintendo |
| En línea | Solo Update, en el menú de depuración, para llegar a GitHub |

**Problemas conocidos**
- Jugar en el dock con la TV todavía no se ha comprobado en una consola. Antes de la 0.2.3 las partidas guardadas no
  cargaban.
- Vistos en una consola, todavía sin arreglar: **el balanceo con la telaraña muestra una sola animación**, y
  **reflejos incorrectos en las ventanas de los edificios**. Un vídeo corto de cada uno, con la carpeta `logs`,
  mostraría qué arreglar (las líneas `swing:` del log dicen qué animaciones de balanceo elige el juego).
- La primera vez que pasas por un sitio nuevo puede haber un tirón breve mientras se preparan los shaders; se guardan para la siguiente vez.
- El disco de EE. UU. solo trae voces en inglés: las de los otros idiomas están en los discos europeos.
- Solo funciona el código de juego de arriba (la edición de EE. UU. y otras ediciones hechas con el mismo código):
  otras ediciones necesitan su propia configuración del recompilador.

En la [lista de cambios](CHANGELOG.md) (en inglés) está lo que cambió en cada versión.

## Se buscan testers

El port se juega en una Switch Lite en modo portátil. Lo que más ayuda ahora son más consolas y más partes del
juego. Los reportes en español o en inglés ayudan mucho, con la carpeta `logs`:

| Qué | Cómo ayudar |
|---|---|
| ⚡ **deko3d** (experimental) | Elígelo en la página Gráficos: ¿arranca, la imagen se ve bien, y va más rápido que con OpenGL (el contador del menú de depuración, en el mismo lugar con cada **Renderizador**)? Si se cierra o se ve mal, el siguiente arranque vuelve solo a OpenGL: manda la carpeta `logs`, con `logs/crash.txt` si existe. |
| 📸 **Modo foto, HUD, logros** (nuevo en la 0.5.0) | ¿− + L3 detiene el juego con la cámara libre, y + lo devuelve? ¿Los logros se desbloquean cuando el juego da sus premios? |
| 📺 **En el dock** | Juega con la consola en el dock, en una TV, y cuenta cómo va (el contador del menú de depuración muestra las imágenes por segundo). |
| 🖼️ **720p, 1080p, 16:9** | Prueba las nuevas resoluciones y formas de pantalla, también la vista cercana del 16:9: las imágenes por segundo en una calle concurrida, y cualquier cosa fuera de lugar (una parte del HUD o un marcador que no esté donde debe en 16:9). |
| 📳 **Vibración** | Con Joy-Con o un Pro Controller: ¿se siente bien, y alguna vez se queda vibrando sola? |
| 🕸️ **El balanceo y las ventanas** | Un vídeo corto balanceándote con la telaraña (¿Spider-Man usa siempre el mismo balanceo?) y de ventanas de edificios con reflejos que se vean mal, con la carpeta `logs`. |
| 💾 **Partidas** | Guarda en el juego, sal, vuelve a abrirlo y carga: ¿vuelve tu progreso? |
| 🎮 **Más adelante** | ¿Hasta dónde llegaste? Cualquier cosa que se detenga, se congele o se vea mal por el camino. |
| 🧊 **Se congela** | Si la consola se congela, toma una foto, reiníciala y envía la carpeta `logs` y los archivos más nuevos de `atmosphere/crash_reports/`. Luego prueba una vez manteniendo **L** al arrancar (sin sonido), y otra manteniendo **R** (el renderizador por CPU). |
| 🎨 **La imagen** | Una foto de lo que se dibuje mal, y la carpeta `logs`: sus líneas `perf:` dicen a qué velocidad va y en qué se va el tiempo. |
| 💿 **El formato de tu imagen** | Si tu `.cci`, `.cso` o imagen dividida no es aceptada, envía el registro: dice por qué. |
| 🇪🇺 **Un disco europeo** | El de francés, alemán y español: ¿se puede jugar de principio a fin en una consola, con las **Voices** a tiempo con los labios? El de inglés o el de italiano: ¿lo acepta la página de instalación? Envía el registro, o el SHA-1 que muestra la página. |

Abre un [issue](../../issues/new/choose): el formulario pide todo lo necesario.

## Preguntas frecuentes

<details>
<summary><b>¿Es un emulador?</b></summary>

**No, al menos no para el código del juego.** Un emulador lee las instrucciones x86 del juego una por una
mientras se ejecuta (o las traduce sobre la marcha). Este port usa **recompilación estática**: cada función
del `default.xbe` del juego se traduce a C++ una sola vez, en tu computador, y ese C++ se compila como un
programa normal de Switch. La Switch ejecuta entonces la lógica del juego como código propio.

Lo que el juego le pide a la Xbox (el kernel, los archivos, los hilos, Direct3D 8, DirectSound, los
controles) lo responde el propio código del port, escrito para la Switch. La imagen funciona parecido a los
gráficos de un emulador moderno: los comandos de Direct3D del juego para la GPU de la Xbox se convierten en
comandos de deko3d (u OpenGL) para la GPU de la Switch, con sus shaders traducidos. Mira [Cómo funciona](docs/TECHNICAL.md) (en inglés).
</details>

<details>
<summary><b>¿Por qué el .nro está bloqueado? ¿Por qué no hay una descarga lista para jugar?</b></summary>

Porque el `.nro` *es* el código del juego, traducido al procesador de la Switch. Compartirlo sería compartir
el juego. Por eso las versiones publicadas lo traen **bloqueado**: cifrado (AES-256-GCM) con una clave hecha del
propio `default.xbe` del juego. Sin tu copia del juego no sirve; con ella, la [página de instalación](https://santibros.github.io/SpiderMan2-2004-NX/)
lo desbloquea en tu navegador, en tu dispositivo, y nada de tu juego se sube a ningún sitio. También puedes
compilar el `.nro` a partir de tu copia en un computador. De cualquier forma, guarda para ti el `.nro` que tengas.
</details>

<details>
<summary><b>¿Funciona con la versión de PlayStation 2, GameCube o PC?</b></summary>

No. Son programas distintos: cada versión de *Spider-Man 2* (2004) se hizo para su propia consola, y la
versión de PC es directamente otro juego. Este port funciona **solo con la versión de la Xbox original**. Los
juegos de *Spider-Man* más nuevos (por ejemplo *Marvel's Spider-Man 2*, de 2023) no tienen nada que ver.
</details>

<details>
<summary><b>¿Qué edición del juego de Xbox funciona?</b></summary>

La edición de EE. UU., cuyo `default.xbe` tiene el SHA-1 `853bcb253c5baea2d7e2d9b59e5888b4c87bb402` (ID de título
`4156002B`, versión 4). Desde la 0.4.0 también funciona otra edición si su **código de juego** es el mismo: el
programa en sí (las secciones del xbe, su punto de entrada y sus importaciones, sin la cabecera ni el certificado que
nombran su región), cuyo SHA-1 es `b3d6d36a707840a9dcc047f0302b41edc61dfee2`. Una edición europea hecha con el mismo
código se acepta tal cual, con sus voces. Desde la 0.4.1 también funciona la edición europea en francés, alemán y
español ("Spider-Man 2 (Europe) (Fr,De,Es)", `default.xbe` con SHA-1 `ad4f0d360fc5a1869005331fe50f54a711426029`): es
una compilación posterior del juego (versión 5), pero los datos de su disco son los del de EE. UU. salvo sus voces, sus
películas a 50 Hz y algunos textos, así que un pequeño parche convierte su `default.xbe` en el admitido, y el port usa
las voces y las películas del propio disco. El parche no sirve de nada sin ese `default.xbe`, y solo se publica
bloqueado con él. `build.sh`, la página de instalación y el port lo comprueban y te avisan si
la tuya es distinta. El código recompilado corresponde exactamente a ese código de juego; una edición con otro
código necesitaría su propia configuración del recompilador. Si tienes otra edición, ayuda abrir un issue con su
SHA-1 y su código de juego (el compilador y el port los muestran).
</details>

<details>
<summary><b>¿De dónde saco los archivos del juego?</b></summary>

De tu propio disco. Este proyecto no puede ayudar con eso, y los issues que pidan archivos del juego se
cerrarán. [Cómo conseguir tu juego](docs/INSTALL.es.md#cómo-conseguir-tu-juego) explica las formas habituales de
hacer una copia de tu propio disco.
</details>

<details>
<summary><b>¿Qué formatos de imagen de disco funcionan?</b></summary>

- **`.iso` / `.xiso`**: una XISO recortada (la que hace `extract-xiso`) o un volcado completo del disco (con la
  partición de video al principio, como los de Redump).
- **`.cci`**: las imágenes comprimidas que hace Repackinator para Cerbios.
- **`.cso`**: las imágenes comprimidas (versión 2, LZ4) que hacen Repackinator y `ciso` para StellarOS.
- Cualquiera de ellas **dividida** en partes (`nombre.1.iso`, `nombre.2.iso`, ... o `.1.cci`, `.1.cso`): pon
  todas las partes en la carpeta.
- O los **archivos** del disco: `default.xbe` y la carpeta `data`.

Todas las versiones del port, desde la 0.0.8, leen los mismos formatos. No se leen: archivos comprimidos `.zip`, `.7z` o `.rar` (extráelos primero), imágenes de Xbox 360, ni el CSO
viejo con zlib (versión 1) hecho para la PSP.
</details>

<details>
<summary><b>Mi tarjeta SD está en FAT32 y mi imagen pesa más de 4 GB</b></summary>

FAT32 no admite archivos de más de 4 GB. Usa una imagen dividida (Repackinator la divide solo, y el port lee
las partes como una sola), un `.cci` o `.cso` comprimido (este juego queda en unos 1,5 GB), o los archivos del
disco. O formatea la tarjeta en exFAT.
</details>

<details>
<summary><b>¿Va a velocidad completa?</b></summary>

Sí: en una Switch Lite en modo portátil se juega fluido, al ritmo propio del juego, 30 imágenes por segundo,
como en la Xbox. El contador del menú de depuración lo muestra en pantalla, y si algún sitio con mucho
movimiento baja de 30 puedes subir ahí el reloj de la CPU (hasta 1785 MHz, una velocidad que usan los perfiles de
Nintendo). En el dock todavía no se ha medido.
</details>

<details>
<summary><b>En la 0.4 iba más rápido. ¿Por qué?</b></summary>

Desde la 0.5.0 el port no hace overclock a menos que lo elijas: los relojes de la consola son los predeterminados,
como con cualquier juego. La 0.4.1 y anteriores los subían solas (Auto), y un `settings.ini` de ellas también se lee
con los relojes de la consola. Para más velocidad, abre **Rendimiento** en el menú antes del juego y pon **Overclock**
en **Recomendado**, un overclock medio desde la 0.5.1 (CPU a 1581 MHz, GPU a 614,4 MHz), o en **Personalizado** con la
CPU a 1785 MHz como en la 0.4: más calor y gasto de batería.
</details>

<details>
<summary><b>¿Puede llenar toda la pantalla? ¿Se estira?</b></summary>

Sí, y no. Pon **Pantalla** en **16:9, vista amplia** o **16:9, vista cercana** en el menú de depuración (o en la página Pantalla y HUD del menú antes del juego). El juego se hizo
para TV 4:3, pero su código tiene una cámara 16:9 que Treyarch nunca activó; el port la enciende, y nada se estira.
La vista amplia (wide view) amplía la vista de la cámara, así que ves más ciudad a los lados, y lo que el juego
dibuja plano en la pantalla (el HUD, los menús, los textos) se queda en 4:3 en el centro. La vista cercana (close
view) conserva el ancho de la cámara, como el 16:9 propio del motor: Spider-Man y la ciudad se ven un tercio más
grandes, con un poco menos arriba y abajo, y el HUD y los menús son un décimo más grandes. Las cinemáticas, con franjas negras de cine, llenan el ancho con franjas más finas; los logos y
la demo de la pantalla de título se quedan en 4:3. Si prefieres la imagen 4:3 original, los lados pueden ser negros, la imagen
desenfocada, una telaraña, la telaraña con los colores del traje (rojo, azul y negro), un televisor CRT de los 2000
o de los 70, páginas de cómic, la ciudad de noche, páginas de periódico o un marco con la interfaz del propio juego
alrededor. ¿Juegas en un televisor 4:3? Deja una Pantalla 4:3 y activa **16:9 en 4:3**: la imagen 16:9 va con bandas
dentro de la 4:3, como lo hacía el ajuste Letterbox de la propia Xbox.
</details>

<details>
<summary><b>¿Puede ir a más resolución?</b></summary>

Sí: **Resolution** en el menú de depuración dibuja el juego a 720p (la de la pantalla portátil) o, en el dock,
1080p en vez de los 480p de la Xbox, videos incluidos (1080p en modo portátil dibuja 720p: la pantalla no tiene más
píxeles). Es más trabajo para el chip gráfico de la Switch, que el reloj Auto de la GPU sube; si bajan las imágenes
por segundo, baja un paso. Los videos del disco son de 640×480, así que ganan
bordes más suaves más que detalle nuevo; **Upscaling: Sharp** los deja más definidos.
</details>

<details>
<summary><b>¿Vibra?</b></summary>

Con Joy-Con o un Pro Controller, sí: elige **Vibration** en el menú de depuración (Medium de fábrica). La Switch Lite
no tiene motor de vibración propio, así que en una Lite solo se siente con Joy-Con o un Pro Controller conectados. Si
el juego alguna vez deja una vibración encendida, se apaga sola a los 2 segundos.
</details>

<details>
<summary><b>¿Puedo jugar en español?</b></summary>

Sí. El juego toma el idioma de la consola: con la consola en español (de España o de Latinoamérica), francés,
alemán o italiano, sus menús y subtítulos salen en ese idioma, con los textos que trae cualquier disco. Las voces
son las que tenga tu copia: el disco de EE. UU. solo trae las inglesas, así que siguen en inglés; el disco europeo
con francés, alemán y español trae voces en español (el doblaje de España), que **Voices**, en el menú de
depuración, pone con cualquier texto. Para elegir otro idioma que el de la consola, usa el menú de depuración
(**ZL + ZR + −**) y vuelve a arrancar el port.
</details>

<details>
<summary><b>¿El port se conecta a internet? ¿Me pueden banear?</b></summary>

Solo cuando usas **Actualizar** en el menú de depuración, y entonces solo a GitHub (`api.github.com`, `github.com` y
el servidor de descargas de GitHub): nunca a Nintendo. Si mantienes tu consola sin conexión, actualiza con la página
de instalación. Usar cualquier homebrew requiere firmware personalizado, lo que va
contra las condiciones de Nintendo y puede hacer que una consola sea baneada de los servicios en línea de
Nintendo. Lo habitual es usar el homebrew en un emuMMC y tener una copia de seguridad de tu tarjeta SD.
</details>

<details>
<summary><b>¿Dónde está mi partida y cómo la respaldo?</b></summary>

En `switch/SpiderMan2Xbox/save/`: el juego guarda sus partidas en `save/progress/` como lo haría en el disco
duro de la Xbox, y algunos datos propios en `save/data/`. El port además guarda una copia en
`sdmc:/config/SpiderMan2Xbox/save/`, al día unos segundos después de cada guardado: si al arrancar `save/progress`
está vacía (por ejemplo, una actualización que reemplazó toda la carpeta), la copia vuelve sola. Copia también la
carpeta `save` a un lugar seguro de vez en cuando. `cache/`, a su lado, se puede borrar cuando quieras. Para empezar
desde cero, elige **New Game** en el menú de guardado del juego, o borra `save/` y `sdmc:/config/SpiderMan2Xbox/`.
</details>

<details>
<summary><b>¿Puedo compilarlo en Windows sin WSL, o en una Mac?</b></summary>

El compilador es un script de Linux, así que en Windows funciona en WSL, el Linux gratuito de Microsoft:
`build-windows.cmd` lo instala si hace falta y hace el resto ([paso a paso](docs/INSTALL.es.md#en-windows)).
devkitPro también funciona en macOS, pero el script no se ha probado ahí.
</details>

## Cómo funciona

El juego es el programa x86 `default.xbe`, hecho para el Pentium III de la Xbox y su chip gráfico NV2A. El port:

1. **Recompila el código del juego de antemano** con `xbe_recomp`, del SDK
   [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp): cada función se convierte en C++, que se
   compila para la CPU ARM de la Switch con devkitA64.
2. **Reconstruye el sistema de la Xbox a su alrededor**: las 120 funciones del kernel que importa el juego,
   hilos y temporizadores, archivos (los del disco o los de la imagen de disco), Direct3D 8 con sus push buffers
   y programas de vértices, DirectSound y los controles, como código nativo.
3. **Acomoda el espacio de direcciones de 4 GB de la Xbox** en la memoria que puede tener un programa homebrew
   de Switch, en trozos de 256 MB.
4. **Dibuja** los comandos de Direct3D del juego en la GPU de la Switch con OpenGL (el driver de Mesa, de devkitPro):
   los programas de vértices y los combinadores de píxeles se convierten en shaders GLSL, y las texturas se
   decodifican una vez desde la memoria del juego. deko3d, la API gráfica propia de la consola, también puede
   dibujarlos (experimental), con los shaders compilados en la consola por [libuam](https://github.com/averne/libuam).

Más en [docs/TECHNICAL.md](docs/TECHNICAL.md) (en inglés): el recompilador, la capa de Switch, los formatos de
imagen de disco, las herramientas de desarrollo y la organización del código.

## Compilar desde el código fuente

`build.sh` hace todo: compila las herramientas de PC, recompila tu `default.xbe` y compila el `.nro` con las
herramientas `switch-dev` de [devkitPro](https://devkitpro.org/wiki/Getting_Started), `deko3d`, `switch-mesa` (OpenGL)
y [libuam](https://github.com/averne/libuam), que compila la primera vez:

```sh
bash build.sh --copy-game "/ruta/a/tu/Spider-Man 2.iso"     # o la carpeta del juego, o default.xbe
```

En Windows, `build-windows.cmd` ejecuta el mismo compilador en WSL.

El resultado es `build-switch/SpiderMan2Xbox.nro`, ya armado para la tarjeta SD en `out/sd/`.
[docs/BUILDING.md](docs/BUILDING.md) (en inglés) tiene los detalles, las herramientas que se usan
para desarrollar, las pruebas y cómo se publica una versión.

## Apoyo

Si te gusta este port, puedes apoyar mi trabajo en Ko-fi. ¡Me ayuda a seguir actualizando mis ports y crear nuevos!

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/S4I32A0WMU)

## Créditos

Gracias a quienes hicieron esto posible:

- **Treyarch** y **Activision**, que hicieron el juego. Por favor, apoya el original.
- [**Xbox XBE Recomp**](https://github.com/TGP482/XboxXBE-Recomp) de TGP482: el recompilador y el entorno de la
  Xbox sobre los que está hecho este port (en `sdk/`, con los cambios que se listan en [docs/TECHNICAL.md](docs/TECHNICAL.md)).
- [**Zydis**](https://github.com/zyantific/zydis) (decodificación de x86) y [**toml++**](https://github.com/marzer/tomlplusplus),
  que usa el recompilador.
- [**XbSymbolDatabase**](https://github.com/Cxbx-Reloaded/XbSymbolDatabase), [**Cxbx-Reloaded**](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded)
  y [**xemu**](https://github.com/xemu-project/xemu): para encontrar las funciones del XDK, y como referencia de cómo
  se comportan la Xbox y su GPU.
- [**libnx**](https://github.com/switchbrew/libnx) y la comunidad de switchbrew, [**devkitPro**](https://devkitpro.org)
  (devkitA64, switch-tools, y el port para Switch de [**Mesa**](https://mesa3d.org), el respaldo con OpenGL) y
  [**Atmosphère**](https://github.com/Atmosphere-NX/Atmosphere).
- [**deko3d**](https://github.com/devkitPro/deko3d) de fincs, la API gráfica de la Switch con la que dibuja el port,
  y [**libuam**](https://github.com/averne/libuam) de averne, el compilador de shaders de deko3d como biblioteca, que
  compila los shaders del port en la consola.
- [**sys-clk**](https://github.com/retronx-team/sys-clk): las velocidades de reloj de los perfiles de rendimiento de
  la Switch, a las que se ciñen los ajustes de reloj del menú de depuración.
- Los formatos de imagen de disco: [**extract-xiso**](https://github.com/XboxDev/extract-xiso),
  [**Repackinator** y XboxToolkit](https://github.com/Team-Resurgent/Repackinator) de Team Resurgent (CCI), y
  [**ciso**](https://github.com/antangelo/ciso) de antangelo (CSO), cuyos formatos lee el port; LZ4 de Yann Collet.

Lista completa con licencias: [THIRD_PARTY.md](THIRD_PARTY.md) (en inglés).

## Licencia

El código propio del port (`switch/`, `gl/`, `src/`, `tools/`, `config/`, `build.sh`) está bajo la [licencia MIT](LICENSE).
El SDK en `sdk/` mantiene su propia licencia MIT ([sdk/LICENSE](sdk/LICENSE)), y el resto del código de terceros,
la suya ([THIRD_PARTY.md](THIRD_PARTY.md)). El juego no está incluido y estas licencias no lo cubren de ninguna
forma.

## Aviso legal

Este es un proyecto no oficial hecho por fans. No está afiliado, respaldado ni patrocinado por Activision,
Treyarch, Marvel, Sony Pictures, Microsoft ni Nintendo. *Spider-Man* es una marca registrada de Marvel; Xbox es
una marca registrada de Microsoft; Nintendo Switch es una marca registrada de Nintendo. Aquí no se distribuye
ningún código ni dato del juego en una forma utilizable: el `.nro` de las versiones publicadas está cifrado y solo se
abre con tu propia copia del juego, y lo que desbloquees o compiles con ella es solo para ti.

Usar homebrew requiere firmware personalizado, lo que va contra las condiciones de servicio de Nintendo y puede
hacer que una consola sea baneada de los servicios en línea; esa decisión es tuya. El software se ofrece tal
cual, sin garantía (consulta la [LICENCIA](LICENSE)).

---

<div align="center">

Un proyecto de **SantiBros** · Si te gusta, dale una estrella al repositorio ⭐ y compártelo

</div>
