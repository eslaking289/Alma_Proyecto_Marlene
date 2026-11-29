# Biorreactor Retro

Aplicación web progresiva y host Windows para simular el diseño térmico e hidráulico de un biorreactor con serpentín helicoidal.

## Descargas

- [Ejecutable Windows x64](./public/Biorreactor.exe?raw=true)
- [Paquete portátil](./public/Biorreactor-Portable.zip?raw=true) (incluye `README.md`, `LEEME.txt`, el EXE y el HTML)
- [HTML autónomo](./public/Biorreactor.html?raw=true)

El host requiere Windows x64 y WebView2 Runtime. El ejecutable no está firmado; SmartScreen puede mostrar una advertencia. Si descargaste el archivo de este repositorio, selecciona **Más información → Ejecutar de todas formas**. En equipos administrados esta opción puede estar bloqueada.

## Abrir sin EXE

Requiere Python 3.7 o posterior. Desde la carpeta del proyecto ejecuta:

```bash
python run.py
```

Se abrirá la aplicación en el navegador. Deja la ventana de terminal abierta y pulsa Ctrl+C para cerrarla. El lanzador usa la biblioteca estándar de Python y sirve la interfaz y los cálculos web existentes.

## Desarrollo

Requisitos: Node.js y npm.

```bash
npm install
npm run dev
npm run lint
npm run build
```

Este repositorio no tiene pruebas automatizadas configuradas.

## Compilar para Windows

En Linux se requieren MinGW-w64 x64, windres, zip, unzip, curl, Python 3 e ImageMagick/icotool. El script `build.sh` descarga el SDK WebView2 de NuGet.

```bash
bash build.sh
```

## Estructura

- `src/`: interfaz React/TypeScript.
- `native/`: host Win32/WebView2 y recursos.
- `public/`: HTML autónomo, iconos y ejecutable.

Licencia y contacto: no especificados.
