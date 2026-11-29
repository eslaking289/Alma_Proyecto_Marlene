# Biorreactor · Edición Retro

Aplicación web progresiva y host nativo para Windows de un simulador de diseño térmico e hidráulico de biorreactor con serpentín helicoidal.

![Lenguaje principal](https://img.shields.io/github/languages/top/eslaking289/Alma_Proyecto_Marlene)

## Descargas

- [Ejecutable Windows x64](./public/Biorreactor.exe?raw=true)
- [Paquete portátil](./public/Biorreactor-Portable.zip?raw=true)
- [HTML autónomo](./public/Biorreactor.html?raw=true)

El ejecutable es portátil, no un instalador MSI. Requiere Windows x64 y WebView2 Runtime para abrir la vista nativa. El loader incluido no contiene el runtime. El binario no está firmado y Windows podría mostrar SmartScreen.

## Requisitos

- Node.js y npm compatibles con las versiones declaradas en `package.json`.
- Windows x64 para el host nativo.
- Para reconstruir el host desde Linux: MinGW-w64 x64, `windres`, `zip`, `unzip`, `curl`, Python 3 e ImageMagick/icotool.

## Instalación y desarrollo

```bash
npm install
npm run dev
```

Abre `http://localhost:3000`. Compila y valida tipos con:

```bash
npm run build
npm run lint
```

Este repositorio no incluye actualmente pruebas automatizadas (`npm test` no está configurado).

## Compilación nativa

El código Win32/WebView2 está en `native/`; revisa `native/build.sh` y sus herramientas requeridas. La compilación reemplaza el ejecutable de `public/`.

## Estructura

- `src/`: interfaz React/TypeScript.
- `public/`: recursos web, HTML autónomo y descargas.
- `native/`: host nativo Windows, recursos y script de compilación.
- `vite.config.ts`: configuración Vite y PWA.

## Seguridad y configuración

No hay credenciales necesarias para el uso cliente documentado. `.env.example` contiene marcadores de plantilla; nunca guardes secretos reales en Git.

## Contribución

Trabaja en una rama propia, ejecuta build y lint, y documenta las validaciones realizadas.

## Firma digital y SmartScreen

El ejecutable actual no está firmado. El flujo manual `.github/workflows/sign-windows.yml` firma el binario en la rama `audit/cleanup-improvements` cuando se configuran en GitHub Actions los secretos `WINDOWS_SIGNING_CERTIFICATE_BASE64` (certificado PFX codificado en Base64) y `WINDOWS_SIGNING_CERTIFICATE_PASSWORD`. Usa un certificado de firma emitido por una autoridad de confianza; los certificados autofirmados no resuelven el aviso. Aun firmado, SmartScreen puede advertir hasta que el editor y los archivos acumulen reputación.

## Aviso de Microsoft Defender SmartScreen

El ejecutable distribuido no está firmado. En la primera descarga, Windows puede mostrar «Windows protegió su PC». Si descargaste el archivo desde este repositorio y verificaste que sea el EXE esperado, selecciona **Más información → Ejecutar de todas formas**. Esta decisión se aplica a ese archivo en esa computadora; no desactives SmartScreen globalmente. En equipos administrados, la política de la organización puede impedir continuar. [Más información sobre la reputación de SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation).

## Licencia y contacto

- Licencia: [COMPLETAR].
- Autor o contacto: [COMPLETAR].
