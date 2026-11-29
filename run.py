from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import webbrowser

PUBLIC_DIR = Path(__file__).resolve().parent / "public"
ENTRY_POINT = "/Biorreactor.html"


class RequestHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(PUBLIC_DIR), **kwargs)


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 0), RequestHandler) as server:
        url = f"http://127.0.0.1:{server.server_port}{ENTRY_POINT}"
        print(f"Aplicación abierta en {url}")
        print("Deja esta ventana abierta. Pulsa Ctrl+C para cerrar la aplicación.")
        webbrowser.open(url, new=2)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            print("\nServidor detenido.")
