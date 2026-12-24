# Optimizalis

Optimizador de espacio en disco para Windows, escrito en C++ (Win32 + GDI+), en un único ejecutable sin dependencias.

## Qué hace

- **Inicio**: estado del disco, espacio recuperable, limpieza segura en un clic y estadísticas de todo lo liberado.
- **Resultados**: cada categoría en su tarjeta (temporales, cachés de navegadores, aplicaciones y desarrollo, Windows Update, volcados, miniaturas, Windows.old, papelera, proyectos, archivos grandes, comprimidos ya extraídos, duplicados, descargas y restos). Verde = seguro · Amarillo = revisar · Rojo = personal.
- **Comprimidos ya extraídos**: ZIP, RAR, 7z y TAR (.tar.gz, .tgz...) que ya están descomprimidos. Solo se proponen si **todos** sus archivos están en una carpeta con el mismo nombre y tamaño (la carpeta del mismo nombre, otra carpeta a su lado, "extraer aquí" o la del mismo nombre en Escritorio, Documentos o Descargas). Se borra el comprimido y la carpeta se queda; justo antes de borrar se vuelve a comprobar, y no se borra si esa carpeta también está marcada.
- **Detalle**: lista de elementos con filtro, orden por tamaño o nombre, selección múltiple (Mayús+clic, Ctrl+A) y acceso a la ubicación.
- **Restos de programas (desinstalación segura)**: "Desinstalar y limpiar" lanza el desinstalador oficial, espera a que termine (también los procesos que lanza) y busca todo lo que deja: por nombre, por carpeta de instalación y por sus ejecutables, en todas las unidades, accesos directos, tareas programadas, registro (configuración, protocolos, App Paths, inicio automático, firewall, MuiCache y compatibilidad) y servicios huérfanos. Lo que es suyo con seguridad aparece en verde y ya marcado; las carpetas que quedan vacías también se eliminan.
- **Protección**, **Historial** y **Ajustes** (umbrales, color de acento, animaciones y permisos).

## Seguridad

- Nunca borra vídeos, audios ni fotos, ni sueltos ni dentro de carpetas.
- Lo esencial de Windows aparece con candado y no se puede seleccionar; la protección se vuelve a comprobar antes de borrar cada elemento.
- Para borrar hay que escribir `ELIMINAR`. El borrado es permanente (no pasa por la Papelera).
- Cada clave del registro se exporta antes a `copias_registro\` (.reg) y cada tarea programada (.xml) para poder restaurarlas.
- Todo lo eliminado queda anotado en `registro_eliminaciones.txt`.

## Descarga

El ejecutable está en la sección [Releases](../../releases). Doble clic en `Optimizalis.exe`; se recomienda "Elevar permisos" para limpiar también Windows Update, el Temp de Windows y el registro del sistema.

## Compilar

Requiere [MinGW-w64](https://www.mingw-w64.org/) (`g++` y `windres`) en el PATH:

```bat
codigo_fuente\compilar.bat
```

Genera `Optimizalis.exe` en la carpeta principal.

## Licencia

[MIT](LICENSE)
