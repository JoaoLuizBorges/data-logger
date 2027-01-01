
# Data Logger

Firmware desenvolvido para **armazenamento e registro de dados** em cartão SD, utilizando um microcontrolador STM32 como parte do desenvolvimento do sistema de aquisição e telemetria do robô *Teiú*.

O projeto teve como objetivo principal desenvolver uma camada de armazenamento independente, capaz de estabelecer comunicação com um cartão SD por meio da interface SPI e utilizar um sistema de arquivos para registrar informações de forma persistente.

Além da implementação da comunicação com o cartão, foi desenvolvido um módulo de logging integrado ao FatFs, responsável pelo gerenciamento dos arquivos e pelas operações de escrita dos registros.

O projeto também contempla a utilização do FreeRTOS, permitindo que o processo de armazenamento seja executado em uma tarefa dedicada, separado das demais operações da aplicação.

---

## Objetivos

O desenvolvimento foi conduzido com os seguintes objetivos:

- Estabelecer a comunicação entre o microcontrolador STM32 e o cartão SD;
- Implementar um driver de comunicação SPI para operações com o cartão;
- Desenvolver a sequência de inicialização e identificação do cartão SD;
- Identificar cartões SD convencionais (SDSC) e de alta capacidade (SDHC);
- Implementar operações de leitura e escrita de blocos;
- Integrar o sistema de arquivos FatFs;
- Desenvolver uma camada de abstração para gerenciamento dos arquivos de log;
- Implementar operações de abertura, escrita e fechamento de arquivos;
- Garantir a persistência dos registros por meio da sincronização do sistema de arquivos;
- Integrar o processo de logging ao FreeRTOS.

---

## Comunicação

A comunicação com o cartão SD é realizada por meio da interface **SPI**, configurada em modo Master no periférico SPI1 do STM32.

O driver implementa diretamente a transmissão de comandos e a recepção das respostas do cartão, permitindo controlar as etapas de inicialização, identificação e acesso aos setores de armazenamento.

A seleção do dispositivo é realizada por meio do sinal Chip Select (CS), conectado ao pino PA4 do microcontrolador.

A comunicação utiliza transferências de 8 bits, com polaridade de clock baixa e captura na primeira borda.

De forma simplificada, o fluxo de comunicação pode ser representado como:

```mermaid
graph TD
    STM32 --> SPI1
    SPI1 --> ChipSelect
    ChipSelect --> SDCard
    SDCard --> Response
    Response --> STM32
```

A implementação utiliza transferências SPI por meio das funções da HAL, com controle explícito dos comandos e das respostas recebidas.

---

## Inicialização do cartão SD

O processo de inicialização foi desenvolvido com base na sequência de comandos definida pelo protocolo de comunicação SD.

Durante essa etapa, o driver executa as operações necessárias para colocar o cartão em estado operacional e identificar sua capacidade de armazenamento.

Os principais comandos utilizados são:

| Comando | Função |
|---|---|
| CMD0 | Reinicialização do cartão e entrada no estado Idle |
| CMD8 | Verificação das condições de interface e tensão |
| CMD55 | Prefixo para comandos específicos da aplicação |
| ACMD41 | Inicialização do cartão |
| CMD58 | Leitura do registrador OCR |
| CMD16 | Configuração do tamanho do bloco em 512 bytes |

A identificação do tipo de cartão é realizada por meio da leitura do registrador OCR.

Com base nessa informação, o driver diferencia duas formas de endereçamento:

- **SDSC:** utiliza endereçamento baseado em bytes;
- **SDHC:** utiliza endereçamento baseado em setores.

Essa diferenciação é importante para garantir que as operações de leitura e escrita sejam realizadas nos endereços corretos.

---

## Driver SPI

Foi desenvolvido um driver próprio para abstrair as operações de comunicação com o cartão SD.

A implementação contempla funções específicas para seleção do dispositivo, transmissão de comandos, controle de tempo de resposta e transferência de blocos de dados.

Entre as principais funcionalidades implementadas estão:

- `SD_Init()`: inicialização e identificação do cartão;
- `SD_SendCommand()`: transmissão de comandos e recepção das respostas;
- `SD_ReadBlocks()`: leitura de setores do cartão;
- `SD_WriteBlocks()`: escrita de setores do cartão;
- `SD_Select()`: seleção do cartão por meio do Chip Select;
- `SD_Deselect()`: liberação do barramento;
- `SD_IsReady()`: verificação da disponibilidade do cartão.

As operações de leitura e escrita utilizam blocos de **512 bytes**, conforme o tamanho de bloco definido na implementação.

O fluxo simplificado de uma operação de escrita pode ser representado como:

```mermaid
graph TD
    A[Início da escrita] --> B[Selecionar cartão]
    B --> C[Enviar CMD24]
    C --> D{Resposta válida?}
    D -->|Não| E[Retornar erro]
    D -->|Sim| F[Enviar token de escrita]
    F --> G[Transmitir 512 bytes]
    G --> H[Receber resposta]
    H --> I{Escrita aceita?}
    I -->|Não| E
    I -->|Sim| J[Aguardar cartão pronto]
    J --> K[Desselecionar cartão]
    K --> L[Finalizar operação]
```

A implementação também contempla mecanismos de timeout para evitar que determinadas operações permaneçam aguardando indefinidamente uma resposta do dispositivo.

---

## Sistema de arquivos

Para o gerenciamento dos arquivos armazenados no cartão SD, foi utilizada a biblioteca **FatFs**.

Essa camada permite trabalhar com arquivos e diretórios sem a necessidade de implementar diretamente a organização dos dados no sistema de arquivos.

A integração foi estruturada no módulo `logger.c`, responsável por disponibilizar uma interface simplificada para a aplicação.

As operações principais são:

| Função | Responsabilidade |
|---|---|
| `Logger_Open()` | Montagem do sistema de arquivos e abertura do arquivo de log |
| `Logger_Write()` | Escrita de novos registros |
| `Logger_Close()` | Sincronização, fechamento e desmontagem do sistema de arquivos |

Durante a abertura, o sistema verifica a disponibilidade do cartão, monta o sistema de arquivos e abre o arquivo `ROBOT.TXT`.

A abertura utiliza a opção `FA_OPEN_ALWAYS`, permitindo criar o arquivo caso ele ainda não exista ou acessar um arquivo já existente.

O ponteiro de escrita é posicionado no final do arquivo, permitindo acrescentar novos registros sem sobrescrever o conteúdo anterior.

Caso o arquivo esteja vazio, um cabeçalho é criado automaticamente.

---

## Registro de dados

O arquivo utilizado para armazenamento dos registros é denominado `ROBOT.TXT`.

A estrutura de cabeçalho definida na implementação utiliza o formato CSV, permitindo organizar as informações em campos separados por vírgulas.

```csv
timestamp,latitude,longitude,satellites,status
```

Essa estrutura foi definida considerando as informações de telemetria utilizadas pelo sistema do Teiú, incluindo informações temporais, posicionamento geográfico e estado do sistema.

A função `Logger_Write()` recebe uma string contendo o registro a ser armazenado e executa as seguintes operações:

1. Verificação do estado de abertura do arquivo;
2. Identificação do tamanho do registro;
3. Execução da operação de escrita por meio do FatFs;
4. Verificação da quantidade de bytes efetivamente escritos;
5. Sincronização do arquivo utilizando `f_sync()`.

A sincronização permite solicitar ao sistema de arquivos a gravação dos dados pendentes no dispositivo de armazenamento.

Essa etapa é particularmente importante em aplicações embarcadas nas quais a perda de alimentação pode interromper o funcionamento do sistema.

---

## Integração com FreeRTOS

O processo de logging foi integrado ao FreeRTOS por meio de uma tarefa dedicada, denominada `DataLoggerTask`.

A utilização de uma tarefa independente permite separar as operações de armazenamento do fluxo principal da aplicação.

Durante a inicialização, a tarefa tenta abrir o arquivo de log. Caso a operação não seja concluída com sucesso, novas tentativas são realizadas após intervalos de espera.

Após a inicialização, a tarefa executa continuamente as operações de registro.

O fluxo simplificado pode ser representado como:

```mermaid
graph TD
    A[DataLoggerTask] --> B[Logger_Open]
    B --> C{Arquivo aberto?}
    C -->|Não| D[osDelay 1000 ms]
    D --> B
    C -->|Sim| E[Gerar registro]
    E --> F[Logger_Write]
    F --> G[Sincronizar arquivo]
    G --> H[osDelay 1000 ms]
    H --> E
```

Na implementação de teste, são gerados registros sequenciais com um contador incremental, permitindo verificar o funcionamento das operações de escrita e a persistência dos dados.

A estrutura foi preparada para utilização com informações provenientes dos demais subsistemas do robô.

---

## Validação

O desenvolvimento permitiu trabalhar individualmente nas diferentes etapas do processo de armazenamento.

Foram contempladas as seguintes operações:

- Comunicação SPI entre o STM32 e o cartão SD;
- Transmissão e interpretação das respostas aos comandos;
- Inicialização do cartão;
- Identificação de cartões SDSC e SDHC;
- Leitura e escrita de blocos de 512 bytes;
- Montagem do sistema de arquivos FatFs;
- Criação e abertura de arquivos;
- Posicionamento do ponteiro de escrita;
- Criação automática do cabeçalho;
- Verificação da quantidade de bytes escritos;
- Sincronização dos registros com o cartão SD;
- Execução do processo de logging em uma tarefa FreeRTOS.

---

## Desenvolvimento

O projeto foi desenvolvido de maneira modular, separando as responsabilidades de comunicação com o hardware, gerenciamento do sistema de arquivos e registro das informações.

A implementação do driver SPI permitiu trabalhar diretamente com os comandos do protocolo SD, enquanto a integração com FatFs disponibilizou uma camada de abstração para o gerenciamento dos arquivos.

Essa separação facilita a manutenção do firmware e permite que o módulo de logging seja utilizado por diferentes partes da aplicação sem a necessidade de manipular diretamente as operações de baixo nível do cartão.

A utilização do FreeRTOS também estabelece uma estrutura para a execução independente das operações de armazenamento, permitindo sua integração com outros processos de aquisição de dados.

---

## Relação com o projeto Teiú

Este projeto representa uma etapa do desenvolvimento do sistema de armazenamento e telemetria do robô móvel **Teiú**.

A implementação foi desenvolvida para permitir o registro persistente de informações provenientes dos diferentes subsistemas do robô, incluindo dados relacionados ao posicionamento e ao estado operacional.

No projeto principal, o armazenamento em cartão SD faz parte da arquitetura responsável pelo registro das informações de operação do robô.

A integração com os demais subsistemas, incluindo aquisição GNSS, gerenciamento das tarefas, organização dos registros e interação com os dados de telemetria, é documentada no repositório principal do Teiú.

Este repositório deve ser entendido como a implementação do subsistema de armazenamento e logging, contemplando desde a comunicação de baixo nível com o cartão SD até a interface de gravação dos dados.

---

## Tecnologias

* **C**
* **STM32F446RE**
* **STM32 HAL**
* **SPI**
* **SD Card**
* **SD Card Protocol**
* **FatFs**
* **FreeRTOS**
* **CMSIS-RTOS2**
* **UART**
* **CSV**
* **Embedded Data Logging**

---

## Projeto principal

A implementação integrada ao sistema completo do robô está disponível no projeto:

**Teiú - Mobile Robot**

Este repositório documenta o desenvolvimento do subsistema de armazenamento, enquanto o repositório principal apresenta sua utilização dentro da arquitetura completa do robô.

---

## Contexto

Este projeto integra o desenvolvimento do robô móvel **Teiú**, desenvolvido como um projeto de engenharia/TCC.
