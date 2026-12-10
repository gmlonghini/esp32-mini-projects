# Documentação de hardware

![Esquemático do hardware](schematic.png)

## Ligações principais

O firmware deste projeto controla o módulo de relé pelo `GPIO2` (`RELAY_GPIO`)
com nível ativo alto. O módulo de relé recebe `+5 V` no pino `+`, `GND` no pino
`-` e o sinal de controle no pino `S`.

No lado dos contatos, o positivo da fonte de 5 V entra em `COM`. O terminal
`NO` alimenta o positivo da bomba quando o relé é acionado. O negativo da bomba
volta ao `GND` da fonte de 5 V.

O display ST7789 permanece ligado ao ESP32-S3 conforme o mapa de pinos usado no
firmware: MOSI `GPIO11`, SCLK `GPIO12`, CS `GPIO10`, DC `GPIO9`, RST `GPIO14`,
VCC/BL em `3V3` e GND comum.

> Confirme a pinagem do seu módulo de relé e a corrente nominal da bomba antes
> de energizar. A fonte de 5 V deve suportar a corrente de partida da bomba.
