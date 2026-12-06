# Camera Snapshot — ESP32-P4-EYE

Aplicação simples para a ESP32-P4-EYE que detecta o pressionamento do botão superior dos três botões alinhados, conectado ao GPIO3, captura uma foto com a câmera e exibe o resultado no LCD.

A câmera é inicializada pelo BSP da placa. A imagem é capturada em RGB565, ajustada para o tamanho do display e enviada diretamente ao LCD.

## Demonstração

![Demonstração do projeto](docs/demo.jpg)

## Ajustes manuais no `sdkconfig`

- **Revisão mínima do chip: v1.0** (`CONFIG_ESP32P4_REV_MIN_FULL=100`)  
  Permite gerar e executar o firmware no ESP32-P4 de revisão v1.0.

- **Versão do log do bootloader: 1** (`CONFIG_BOOTLOADER_LOG_VERSION=1`)  
  Mantém o formato de bootloader compatível com a configuração utilizada pelo projeto.

- **Tamanho da flash: 16 MB** (`CONFIG_ESPTOOLPY_FLASHSIZE="16MB"`)  
  Alinha a configuração do firmware com a memória flash física da placa.

Essas são as alterações feitas diretamente no projeto. As configurações de PSRAM, CPU, câmera, LCD e periféricos da placa são fornecidas ou selecionadas pelo BSP da ESP32-P4-EYE.
