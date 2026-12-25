# Optimizalis

Te dice qué sobra en tu ordenador, por qué sobra y qué pasa si lo quitas. Y lo que no debe tocarse, no lo toca.

![Inicio: cuánto sobra y el disco medido como con una regla](docs/inicio.webp)

[![Pruebas](https://github.com/Solrak06/optimizalis/actions/workflows/pruebas.yml/badge.svg)](https://github.com/Solrak06/optimizalis/actions/workflows/pruebas.yml)

Programa de Windows en C++ con Win32 y GDI+, en un solo archivo, sin cuenta y sin internet. Es del **ecosistema LIS**.

## Descargar

Baja `Optimizalis.exe` de [Releases](https://github.com/Solrak06/optimizalis/releases/latest), ponlo en una carpeta suya y ábrelo. No se instala nada. Está hecho para Windows 10 y 11, y probado en Windows 11.

El programa no está firmado, así que la primera vez Windows puede avisar: **Más información → Ejecutar de todas formas**.

## En el móvil

El icono del teléfono, arriba en la ventana (o Ctrl+F, «Usar en el móvil»), enseña un código QR. Se escanea con la cámara y se
abre una versión sencilla en el navegador, sin instalar nada.

Trae el estado del disco y del equipo, y lanza un análisis. Desde el móvil no se borra nada, a propósito.

- Hace falta que el móvil esté en **la misma wifi** y que el programa siga abierto. La primera vez Windows pregunta si deja pasar
  la conexión: hay que permitirla en redes privadas. En la wifi de una universidad o un bar no suele funcionar, y es mejor no usarlo.
- El QR lleva una clave nueva cada vez y se apaga al cerrar el programa o tras una hora sin uso. No pasa por internet, pero dentro
  de tu wifi va sin cifrar: úsalo en casa.

## Empezar

1. Pulsa **Analizar** (F5). Lee los discos una vez y de ahí sale todo lo demás. No borra nada.
2. **Liberar** quita solo lo que se rehace solo: copias, temporales y cachés.
3. Si quieres más sitio, **Elegir a mano**: cada grupo dice qué es y qué pasa si lo quitas.

| El disco, en un mapa | Qué se puede quitar |
|---|---|
| ![Cada carpeta ocupa en pantalla lo que ocupa en el disco; lo rayado se puede liberar](docs/espacio.webp) | ![Tres niveles: se rehace solo, míralo antes y es tuyo](docs/limpieza.webp) |
| **Puesta a punto** | **Protegido** |
| ![Lo que frena el ordenador y cómo arreglarlo](docs/puesta-a-punto.webp) | ![Pregúntale por cualquier ruta si se podría borrar](docs/protegido.webp) |

## Qué hace

| Sección | Para qué |
|---|---|
| **Inicio** | Cuánto sobra, el disco medido como con una regla y lo que pide atención en el ordenador. |
| **Limpieza** | 16 grupos en tres niveles. **Se rehace solo**: temporales, navegadores, aplicaciones, gráficos de juegos, paquetes de programación y Windows. **Míralo antes**: proyectos, modelos y dependencias, Windows anterior, Papelera, comprimidos ya extraídos, restos de programas y accesos rotos. **Es tuyo**: archivos grandes, descargas antiguas y repetidos. |
| **Espacio** | El disco en un mapa: cuanto más ocupa una carpeta, más grande sale. Lo que se puede liberar va rayado. |
| **Buscar** | Cualquier archivo o carpeta mientras escribes, sin tildes ni mayúsculas. |
| **Programas** | Lo instalado, cuánto ocupa y cuándo lo abriste por última vez. Al desinstalar usa su propio desinstalador y después busca lo que haya dejado: carpetas, accesos, tareas, registro y servicios sin dueño. |
| **Puesta a punto** | Sitio en el disco, lo que se abre al encender, memoria, reinicios pendientes, plan de energía, salud del disco, TRIM, hibernación y componentes de Windows. Los programas del arranque se apagan y se encienden con un interruptor, igual que en el Administrador de tareas. |
| **Protegido** | Pregúntale por cualquier ruta si se podría borrar, y añade tus carpetas intocables. |
| **Historial** | Cada cosa que se ha quitado, con un botón para recuperar lo que siga en la Papelera o tenga copia. |

### Afinar una búsqueda

| Se escribe | Encuentra |
|---|---|
| `acta junio` | Lo que lleva las dos palabras |
| `*.pdf en:descargas` | Los PDF que hay en Descargas |
| `tipo:vídeo >500mb` | Vídeos de más de 500 MB |
| `tipo:documento viejo:1a` | Documentos sin tocar desde hace un año |
| `informe nuevo:7d -copia` | De esta semana y sin la palabra «copia» |

## Por qué no rompe nada

**Todo está prohibido salvo lo que se sabe seguro que sobra.** No hay una lista de lo que no se puede borrar: hay una lista, corta, de lo que sí.

- **No se tocan nunca**: Windows, sus controladores y su recuperación; fotos, vídeos y música, estén donde estén; contraseñas, correo, claves y carteras; discos de máquinas virtuales; programas y juegos instalados; lo que esté en marcha; tus carpetas protegidas y las de otras cuentas.
- **Se comprueba dos veces**: al analizar y otra vez justo antes de borrar cada cosa, siguiendo los enlaces hasta donde llevan de verdad.
- **Lo tuyo va siempre a la Papelera.** Solo se borra del todo lo que se rehace solo.
- **Un comprimido** se propone si todo lo que lleva dentro está ya en una carpeta, comparando el contenido y no solo el nombre. **Un repetido**, si es igual byte a byte a otro que se queda y además está en Descargas o su nombre dice que es una copia.
- **Un `node_modules`** o una compilación, solo si hay con qué rehacerla y nada de dentro está en Git. Una carpeta `dist` o `build`, además, solo si el proyecto le dice a Git que no la guarde. Si otro programa la arranca desde ahí, se queda.
- **Un resto** de un programa, solo si dentro no hay más que registros y cachés. Que nada instalado se llame así no basta: los juegos portátiles guardan ahí sus partidas.
- **Un temporal**, si lleva tres días quieto. Los documentos y los proyectos de Git que haya en Temp se quedan.
- **Una copia de seguridad** no se propone aunque ocupe mucho.
- **Del registro** se guarda copia antes de quitar una clave.

La prueba del motor levanta un ordenador de mentira, con dos discos, e intenta borrarlo todo: cada archivo, escrito de siete maneras y por cuatro caminos. Después pregunta por decenas de miles de rutas del ordenador en el que corre (Windows, servicios, controladores y lo que esté abierto) y ninguna puede salir permitida.

## Atajos

| Tecla | Hace |
|---|---|
| F5 | Analizar |
| Ctrl+Intro | Liberar lo marcado |
| Ctrl+1 … Ctrl+9 | Ir a cada sección, por su puesto en el menú |
| Ctrl+F | Ir a una sección, un grupo o un programa |
| Esc · Retroceso | Volver · Subir una carpeta en el mapa |
| Ctrl+T · Ctrl++ · Ctrl+− · Ctrl+0 | Claro u oscuro · Letra más grande · Más pequeña · Normal |

También puedes soltar un archivo o una carpeta en la ventana: te dice si se podría borrar.

## Tus datos

Los ajustes, el historial y las copias del registro quedan en la carpeta `datos/`, al lado del programa. No sale nada de tu ordenador. Si vienes de la versión 2, tu historial y tus ajustes pasan solos y los archivos antiguos se quedan donde estaban.

No pide permisos de administrador. Si se los das desde Ajustes → Permisos, ve además las actualizaciones ya instaladas y los registros de Windows, con las mismas protecciones.

## Compilar

Con el MinGW de [Code::Blocks](https://www.codeblocks.org) o [MinGW-w64](https://www.mingw-w64.org), doble clic en `compilar.bat`. Deja `Optimizalis.exe` en esta carpeta. También vale `mingw32-make`.

## Para programar

- `lis/`: la base común de la familia (ventana, temas, componentes, accesibilidad). Es la misma, byte a byte, en Corvalis y Vesperalis.
- `src/`, el motor: `Guarda` decide qué se puede borrar, y nada se borra sin pasar por ella; `Indice` lee los discos una sola vez; `Analisis` saca los grupos; `Comprimidos`, `Programas`, `Registro` y `Puesta`, lo que dice su nombre; `Borrado` lo quita y lo apunta.
- `src/`, las pantallas: `Inicio`, `Limpieza`, `Espacio`, `Buscar`, `Programa`, `Equipo`, `Protegido` y `Ajustes`, con `Acciones` para lo que pasa al pulsar.
- `mingw32-make pruebas` pasa la prueba del motor en una carpeta aparte. `mingw32-make interfaz` abre el programa con datos inventados y lo usa como un lector de pantalla.
- `Optimizalis.exe --ejemplo` lo abre con un ordenador inventado: no lee ni borra nada.
- [DESIGN.md](DESIGN.md) explica las decisiones de diseño.

## La familia LIS

| Programa | Para qué |
|---|---|
| [Universalis](https://github.com/Solrak06/universalis) | Estudios: asignaturas, pruebas y calendario |
| [Nefralis](https://github.com/Solrak06/nefralis-web) | Gimnasio, en el móvil |
| [Arcalis](https://github.com/Solrak06/arcalis) | Todos tus juegos en un sitio |
| Corvalis | Noticias, en una portada y en un noticiero |
| Vesperalis | Diario, hábitos y tareas |

## Licencia

[MIT](LICENSE). La letra y los iconos tienen la suya: están en [LICENCIAS-DE-TERCEROS.md](LICENCIAS-DE-TERCEROS.md).
