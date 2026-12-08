# QR Code Demo · ESP32-S3 + ST7789

Demonstração de uma interface gráfica com **ESP32-S3**, **LVGL** e display TFT
ST7789. O firmware inicializa o display por SPI, cria uma tela em RGB565 e
exibe um QR Code que aponta para um vídeo no YouTube.

![Montagem do ESP32-S3 com display ST7789](docs/hw.jpg)


## Hardware

- ESP32-S3;
- módulo TFT LCD de 2,8" WeAct Studio com controlador ST7789;
- protoboard e jumpers;
- alimentação de 3,3 V.

### Ligações

| Sinal do display | GPIO ESP32-S3 / alimentação |
| --- | ---: |
| MOSI | GPIO11 |
| SCLK | GPIO12 |
| CS | GPIO10 |
| DC | GPIO9 |
| RST | GPIO14 |
| MISO | não conectado |
| VCC | 3,3 V |
| BL | 3,3 V |
| GND | GND comum |

O MISO não é usado pelo projeto: `PIN_MISO` está definido como `-1` porque o
firmware apenas envia dados para o display. O VCC e o backlight (`BL`) devem
ser ligados conforme a pinagem e os limites elétricos do módulo utilizado.

![Esquemático de ligação do ESP32-S3 ao display ST7789](docs/schematic.png)

> Todos os GNDs devem estar interligados. Confira a identificação dos pinos no
> seu módulo antes de energizar o circuito, pois a disposição pode variar entre
> fabricantes.

## Funcionamento

Na inicialização, o firmware:

1. configura os pinos GPIO do display;
2. inicializa o barramento SPI2 a 80 MHz;
3. executa o reset e a sequência básica de inicialização do ST7789;
4. configura o LVGL e o tick de 1 ms usando `esp_timer`;
5. cria o display com renderização parcial;
6. cria o texto e o QR Code na tela;
7. inicia a task que chama `lv_timer_handler()` a cada 10 ms.

O QR Code é gerado a partir deste endereço:

```text
https://youtu.be/dQw4w9WgXcQ
```

O display físico é configurado como 240 × 320, mas a rotação 1 do ST7789 faz
com que a área lógica usada pelo LVGL seja 320 × 240.


## Compilar e gravar

É necessário ter o ESP-IDF instalado e configurado no terminal. O projeto usa
o alvo `esp32s3` e está configurado para flash de 16 MB.

```bash
source /caminho/para/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Substitua `/dev/ttyUSB0` pela porta serial da sua placa. Para sair do monitor,
pressione `Ctrl+]`.

O binário gerado fica em:

```text
build/qr-code-demo.bin
```
