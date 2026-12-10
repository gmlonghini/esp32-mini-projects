# Beverage QR Dispenser · ESP32-S3 + ST7789

Dispensador de bebidas com **ESP32-S3**, display TFT ST7789, cadastro web e
acionamento de uma bomba d'água de 5 V por módulo relé.

## Hardware

- ESP32-S3;
- módulo TFT LCD ST7789 de 2,8";
- módulo relé de 5 V;
- bomba d'água de 5 V;
- fonte de 5 V para o relé e a bomba.

### Ligações

| Sinal | ESP32-S3 / alimentação |
| --- | ---: |
| ST7789 MOSI | GPIO11 |
| ST7789 SCLK | GPIO12 |
| ST7789 CS | GPIO10 |
| ST7789 DC | GPIO9 |
| ST7789 RST | GPIO14 |
| ST7789 VCC / BL | 3,3 V |
| ST7789 GND | GND comum |
| Relé `+` / `-` / `S` | 5 V / GND / GPIO2 |
| Relé `COM` / `NO` | 5 V / positivo da bomba |
| Bomba `-` | GND da fonte de 5 V |

![Esquemático de hardware](docs/hw_schematic.png)

> Confirme a pinagem do seu módulo de relé e use uma fonte de 5 V compatível
> com a corrente de partida da bomba.

## Funcionamento

Na inicialização, o firmware:

1. conecta o ESP32-S3 à rede Wi-Fi;
2. consulta o servidor para obter a URL do formulário;
3. exibe o QR Code no display ST7789;
4. consulta `/api/drink` em busca de um novo cadastro;
5. aciona o relé pelo `GPIO2` durante o tempo configurado e bombeia a bebida;
6. exibe a confirmação no display.

## Servidor local

O servidor web usa apenas a biblioteca padrão do Python:

```bash
python3 server/server.py
```

Acesse `http://127.0.0.1:8000/register` para registrar uma bebida. Antes de
gravar o firmware, ajuste o endereço do servidor em `main/http_client.c`, na
constante `HTTP_SERVER_BASE_URL`.

## Compilar e gravar

É necessário ter o ESP-IDF configurado no terminal:

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Ajuste `WIFI_SSID` e `WIFI_PASSWORD` em `main/main.c` conforme a rede utilizada.
