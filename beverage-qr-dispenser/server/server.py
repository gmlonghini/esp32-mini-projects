#!/usr/bin/env python3

import html
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse


HOST = "0.0.0.0"
PORT = 8000

state_lock = threading.Lock()
pending_drink = False
last_registration = {"name": "", "cpf": ""}
used_cpfs = set()


def render_page(title, body):
    return f"""<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>{html.escape(title)}</title>
  <style>
    :root {{ color-scheme: light; font-family: system-ui, sans-serif; }}
    body {{ margin: 0; min-height: 100vh; display: grid; place-items: center;
           background: #f5f7fb; color: #172033; }}
    main {{ width: min(92vw, 420px); padding: 2rem; background: white;
            border-radius: 20px; box-shadow: 0 12px 40px #1d355711; }}
    h1 {{ margin-top: 0; font-size: 1.7rem; }}
    label {{ display: block; margin: 1rem 0 .35rem; font-weight: 650; }}
    input {{ box-sizing: border-box; width: 100%; padding: .8rem;
             border: 1px solid #ccd3df; border-radius: 10px; font-size: 1rem; }}
    button {{ width: 100%; margin-top: 1.4rem; padding: .85rem; border: 0;
              border-radius: 10px; background: #2563eb; color: white;
              font-size: 1rem; font-weight: 700; cursor: pointer; }}
    .error {{ padding: .75rem; border-radius: 10px; background: #fee2e2;
              color: #991b1b; font-weight: 650; }}
    .drink {{ font-size: 6rem; text-align: center; margin: .5rem 0; }}
    .muted {{ color: #64748b; line-height: 1.5; }}
  </style>
</head>
<body><main>{body}</main></body>
</html>"""


def registration_page(message=""):
    feedback = (
        f'<p class="error">{html.escape(message)}</p>'
        if message
        else ""
    )

    return render_page(
        "Cadastro",
        f"""
        <h1>Cadastre-se</h1>
        <p class="muted">Informe seus dados para receber sua bebida.</p>
        {feedback}
        <form method="post" action="/register">
          <label for="cpf">CPF</label>
          <input id="cpf" name="cpf" placeholder="000.000.000-00" required>
          <label for="name">Nome</label>
          <input id="name" name="name" placeholder="Seu nome" required>
          <button type="submit">Enviar</button>
        </form>
        """,
    )


def success_page(name):
    safe_name = html.escape(name)
    return render_page(
        "Aproveite sua bebida",
        f"""
        <div class="drink" role="img" aria-label="Ícone de bebida">🥤</div>
        <h1>Obrigado, {safe_name}!</h1>
        <p class="muted">Seu pedido foi enviado. Desfrute sua bebida!</p>
        """,
    )


class RequestHandler(BaseHTTPRequestHandler):
    def send_body(self, status, content_type, body):
        encoded = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", f"{content_type}; charset=utf-8")
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        self.wfile.write(encoded)

    def do_GET(self):
        global pending_drink

        path = urlparse(self.path).path

        if path in ("/", "/register"):
            self.send_body(200, "text/html", registration_page())
            return

        if path == "/api/drink":
            with state_lock:
                dispense = pending_drink
                name = last_registration["name"] if dispense else ""
                pending_drink = False

            self.send_body(
                200,
                "application/json",
                json.dumps(
                    {"dispense": dispense, "name": name},
                    ensure_ascii=False,
                    separators=(",", ":"),
                ),
            )
            return

        if path == "/api/config":
            host = self.headers.get("Host", f"127.0.0.1:{PORT}")
            self.send_body(
                200,
                "application/json",
                json.dumps(
                    {"form_url": f"http://{host}/register"},
                    separators=(",", ":"),
                ),
            )
            return

        if path == "/success":
            with state_lock:
                name = last_registration["name"]
            self.send_body(200, "text/html", success_page(name))
            return

        self.send_body(404, "text/plain", "Not found")

    def do_POST(self):
        global pending_drink, last_registration

        if urlparse(self.path).path != "/register":
            self.send_body(404, "text/plain", "Not found")
            return

        try:
            length = int(self.headers.get("Content-Length", "0"))
            form = parse_qs(self.rfile.read(length).decode("utf-8"))
            cpf = form.get("cpf", [""])[0].strip()
            name = form.get("name", [""])[0].strip()
        except (ValueError, UnicodeDecodeError):
            self.send_body(400, "text/plain", "Invalid form")
            return

        if not cpf or not name:
            self.send_body(400, "text/plain", "CPF and name are required")
            return

        cpf_key = "".join(character for character in cpf if character.isdigit())
        if not cpf_key:
            cpf_key = cpf.strip().casefold()

        with state_lock:
            if cpf_key in used_cpfs:
                self.send_body(
                    409,
                    "text/html",
                    registration_page("Este CPF já pegou a bebida."),
                )
                return

            used_cpfs.add(cpf_key)
            last_registration = {"name": name, "cpf": cpf}
            pending_drink = True

        self.send_response(303)
        self.send_header("Location", "/success")
        self.send_header("Content-Length", "0")
        self.end_headers()

    def log_message(self, format_string, *args):
        print(f"{self.address_string()} - {format_string % args}")


if __name__ == "__main__":
    server = ThreadingHTTPServer((HOST, PORT), RequestHandler)
    print(f"Servidor disponível em http://127.0.0.1:{PORT}")
    print("Para o ESP32/celular, use o endereço IP desta máquina na rede local.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nEncerrando servidor.")
    finally:
        server.server_close()
