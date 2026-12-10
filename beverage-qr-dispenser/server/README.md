# Servidor local da bebida

O servidor usa apenas a biblioteca padrão do Python.

## Executar

Na raiz do projeto:

```bash
python3 server/server.py
```

Abra `http://127.0.0.1:8000/register` no computador. Para abrir pelo celular,
use o endereço IP do computador na rede local, por exemplo
`http://192.168.1.10:8000/register`.

## Endpoints web

```text
GET  /register
POST /register
GET  /success
```

## Endpoint consumível

```text
GET /api/drink
```

Retorna `{"dispense":true,"name":"Nome"}` uma única vez após um cadastro.
A leitura já reseta o pedido para `false`; leituras seguintes retornam
`{"dispense":false,"name":""}`.
