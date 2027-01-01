
# GNSS Data Logger

Firmware desenvolvido em linguagem C para aquisição, processamento e armazenamento de dados em sistemas embarcados. O projeto reúne um sistema de comunicação com cartão SD através de SPI, gerenciamento de arquivos utilizando FatFs, registro de informações e aquisição de dados de posicionamento por meio de um receptor GNSS.

A arquitetura foi organizada em módulos independentes, permitindo separar as responsabilidades de comunicação, processamento de dados e armazenamento.

## Objetivos

- Implementar um driver de comunicação com cartões SD utilizando SPI.
- Desenvolver operações de leitura e escrita em blocos de 512 bytes.
- Implementar a inicialização e identificação de cartões SD.
- Integrar o sistema de arquivos FatFs para gerenciamento de arquivos.
- Desenvolver uma camada de logging para registro de informações.
- Implementar aquisição de dados GNSS utilizando UART e DMA.
- Desenvolver um parser para interpretação de sentenças NMEA 0183.
- Validar a integridade das sentenças recebidas por meio de checksum.
- Converter coordenadas geográficas para o formato decimal.
- Integrar aquisição e armazenamento de dados utilizando FreeRTOS.

---

# Arquitetura do Sistema

O firmware é dividido em quatro camadas principais:

1. **Comunicação SPI:** responsável pela comunicação de baixo nível com o cartão SD.
2. **Driver SD:** responsável pela inicialização e execução dos comandos do protocolo SD.
3. **FatFs e Logger:** responsáveis pelo gerenciamento de arquivos e armazenamento das informações.
4. **GNSS:** responsável pela recepção, interpretação e validação dos dados de posicionamento.

Essa organização permite que os módulos sejam desenvolvidos e utilizados de maneira independente.

---

# SD Card Driver

## Comunicação SPI

A comunicação com o cartão SD é realizada através da interface SPI1 do microcontrolador STM32.

O barramento é configurado como SPI Master, utilizando comunicação de 8 bits, transmissão MSB First e controle de Chip Select por software.

A seleção do cartão é realizada através do pino GPIO utilizado como CS (Chip Select).

### Configuração SPI

- Interface: SPI1
- Modo: Master
- Tamanho de dados: 8 bits
- Polaridade do clock: Low
- Fase do clock: First Edge
- Ordem de transmissão: MSB First
- Controle de NSS: Software
- Prescaler inicial: 256

A comunicação é realizada através da função `HAL_SPI_TransmitReceive()`, permitindo transmitir comandos e receber respostas do cartão SD.

### Inicialização do cartão

A inicialização segue a sequência de comandos definida pelo protocolo SD.

Entre os comandos utilizados estão:

| Comando | Função |
|---|---|
| CMD0 | Reinicialização do cartão e entrada no modo Idle |
| CMD8 | Verificação da versão e condições de operação |
| CMD16 | Configuração do tamanho do bloco |
| CMD17 | Leitura de um bloco |
| CMD24 | Escrita de um bloco |
| CMD55 | Prefixo para comandos específicos da aplicação |
| ACMD41 | Inicialização do cartão |
| CMD58 | Leitura do registrador OCR |

O processo de inicialização contempla cartões SD de diferentes capacidades, incluindo cartões SDSC e SDHC.

Para cartões SDHC, o endereçamento é realizado diretamente por setores. Para cartões SDSC, o endereço é convertido para bytes.

### Leitura de blocos

A leitura é realizada através do comando CMD17.

O driver envia o endereço do setor solicitado e aguarda o token de início de transmissão (`0xFE`).

Após receber o token, são transferidos 512 bytes de dados, seguidos pela leitura e descarte dos bytes de CRC.

### Escrita de blocos

A escrita utiliza o comando CMD24.

O driver envia o endereço do setor, o token de início de transmissão e os 512 bytes correspondentes ao bloco.

Após a transmissão, é realizada a verificação da resposta do cartão e a espera até que ele esteja pronto para receber novas operações.

### Gerenciamento de estado

O driver disponibiliza funções para inicialização, leitura, escrita e verificação de disponibilidade do cartão.

Os estados de retorno são organizados através de uma enumeração:

- `SD_OK`
- `SD_ERROR`
- `SD_TIMEOUT`
- `SD_NOT_READY`

Essa estrutura permite identificar falhas durante as operações de comunicação e armazenamento.

---

# FATFS

## Sistema de arquivos

O FatFs é utilizado como camada de gerenciamento do sistema de arquivos, permitindo trabalhar com arquivos e diretórios sem precisar manipular diretamente os setores físicos do cartão SD.

A integração permite realizar operações de montagem, abertura, escrita, sincronização e fechamento de arquivos.

O sistema de arquivos é acessado através da estrutura `FATFS`, enquanto os arquivos são manipulados utilizando a estrutura `FIL`.

### Montagem do sistema de arquivos

A montagem é realizada através da função:

`f_mount()`

Durante a inicialização do logger, o sistema de arquivos é montado utilizando a estrutura `USERFatFS` e o caminho `USERPath`.

### Operações utilizadas

| Função | Responsabilidade |
|---|---|
| `f_mount()` | Montagem e desmontagem do sistema de arquivos |
| `f_open()` | Abertura ou criação de arquivos |
| `f_lseek()` | Posicionamento dentro do arquivo |
| `f_size()` | Consulta do tamanho do arquivo |
| `f_write()` | Escrita de dados |
| `f_sync()` | Sincronização dos dados |
| `f_close()` | Fechamento do arquivo |

O arquivo é aberto utilizando as flags `FA_WRITE` e `FA_OPEN_ALWAYS`, permitindo manter o conteúdo existente e criar o arquivo caso ele ainda não exista.

Para evitar sobrescrever registros anteriores, o ponteiro de escrita é posicionado no final do arquivo através de `f_lseek()`.

---

# Logger

## Camada de armazenamento

O módulo Logger foi desenvolvido para abstrair as operações de armazenamento realizadas pelo FatFs.

A camada disponibiliza funções responsáveis pela abertura, escrita e fechamento do arquivo de log.

O controle de estado é realizado através da variável interna `logger_opened`, utilizada para indicar se o arquivo está disponível para operações de escrita.

### Logger_Open()

Responsável pela inicialização do sistema de armazenamento.

O processo contempla:

1. Montagem do sistema de arquivos.
2. Abertura ou criação do arquivo `ROBOT.TXT`.
3. Posicionamento do ponteiro de escrita no final do arquivo.
4. Verificação do tamanho do arquivo.
5. Escrita do cabeçalho caso o arquivo esteja vazio.

O cabeçalho utilizado é:

```csv
timestamp,latitude,longitude,altitude
```

Caso alguma operação essencial de inicialização falhe, a função retorna `0`.

Quando a inicialização é concluída, a variável `logger_opened` é habilitada e a função retorna `1`.

### Logger_Write()

Responsável por registrar informações no arquivo.

A função recebe uma string contendo os dados que serão armazenados.

Antes de realizar a escrita, verifica se o logger está aberto.

A operação utiliza `f_write()` e verifica tanto o resultado da operação quanto a quantidade de bytes efetivamente escritos.

Após uma escrita bem-sucedida, é executado `f_sync()` para solicitar a sincronização dos dados com o dispositivo de armazenamento.

A função retorna:

- `1`: operação realizada com sucesso.
- `0`: falha na operação ou logger indisponível.

### Logger_Close()

Responsável pelo encerramento das operações de armazenamento.

O processo contempla:

1. Sincronização dos dados pendentes.
2. Fechamento do arquivo.
3. Atualização do estado interno do logger.
4. Desmontagem do sistema de arquivos.

---

# GNSS

## Aquisição de dados

O módulo GNSS é responsável pela aquisição e interpretação de informações provenientes de um receptor de posicionamento global.

A comunicação é realizada através da UART5 do microcontrolador STM32, utilizando DMA para receber continuamente os dados transmitidos pelo receptor.

O firmware interpreta as informações recebidas através do protocolo NMEA 0183, identificando sentenças específicas para extrair dados de posicionamento, qualidade do sinal, quantidade de satélites e informações temporais.

### Comunicação UART e DMA

A recepção é inicializada através da função:

`HAL_UART_Receive_DMA()`

Os dados são armazenados em um buffer definido por `GNSS_RX_SIZE`.

O processamento utiliza o registrador de contagem restante do DMA através da macro:

`__HAL_DMA_GET_COUNTER()`

Com essa informação, o firmware calcula a posição atual de escrita no buffer e identifica quais bytes ainda precisam ser processados.

A variável `gnss_old_pos` armazena a posição anteriormente processada.

Quando a posição atual é diferente da posição anterior, os novos bytes são encaminhados individualmente para o parser.

O processamento contempla também a condição de wrap-around, quando o DMA retorna ao início do buffer após atingir seu limite.

A interrupção de Half Transfer (HT) é desabilitada através de:

`__HAL_DMA_DISABLE_IT()`

Dessa forma, o processamento é controlado pela leitura da posição atual do DMA dentro da função `gnss_process()`.

---

## Protocolo NMEA 0183

O NMEA 0183 é um protocolo utilizado para transmissão de informações entre equipamentos de navegação e posicionamento.

É amplamente utilizado por receptores GNSS para disponibilizar informações como coordenadas geográficas, velocidade, altitude, horário UTC, data e qualidade da solução de posicionamento.

O protocolo utiliza sentenças textuais ASCII, transmitidas sequencialmente através de uma interface serial.

Cada sentença possui uma estrutura delimitada por caracteres específicos, permitindo que o equipamento receptor identifique e interprete os campos individualmente.

### Estrutura de uma sentença NMEA

Uma sentença NMEA convencional apresenta a seguinte estrutura:

```text
$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
```

Os principais elementos são:

| Elemento | Descrição |
|---|---|
| `$` | Identificador de início da sentença |
| `GP` | Identificador do emissor ou constelação |
| `GGA` | Identificador do tipo de sentença |
| `,` | Separador de campos |
| `*` | Início do campo de checksum |
| `47` | Valor hexadecimal do checksum |
| `CR/LF` | Delimitadores de final de linha |

O identificador inicial pode variar de acordo com o fabricante e o tipo de receptor.

Por exemplo, `GP` é utilizado em sentenças associadas ao GPS, enquanto outros identificadores podem representar diferentes constelações ou equipamentos GNSS.

O parser implementado identifica as sentenças GGA e RMC independentemente dos dois primeiros caracteres do identificador, verificando os caracteres correspondentes ao tipo da mensagem.

### Sentença GGA — Global Positioning System Fix Data

A sentença GGA fornece informações relacionadas à solução de posicionamento e à qualidade do fix.

Exemplo:

```text
$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47
```

Principais campos:

| Campo | Informação | Exemplo |
|---|---|---|
| 1 | Horário UTC | 123519 |
| 2 | Latitude | 4807.038 |
| 3 | Hemisfério da latitude | N |
| 4 | Longitude | 01131.000 |
| 5 | Hemisfério da longitude | E |
| 6 | Qualidade do fix | 1 |
| 7 | Quantidade de satélites | 08 |
| 8 | HDOP | 0.9 |
| 9 | Altitude | 545.4 |
| 10 | Unidade da altitude | M |

O campo de qualidade do fix indica a condição da solução de posicionamento.

Entre os valores convencionais estão:

- `0`: sem fix.
- `1`: posicionamento GPS válido.
- `2`: posicionamento diferencial.
- `4`: solução RTK fixa.
- `5`: solução RTK flutuante.

A implementação utiliza o campo de fix para determinar a validade do posicionamento.

Quando o valor é igual a zero, `data->valid` é definido como `false`, indicando ausência de solução válida.

Quando existe fix, são extraídas as informações de horário, coordenadas, quantidade de satélites, HDOP e altitude.

### Sentença RMC — Recommended Minimum Specific GNSS Data

A sentença RMC disponibiliza um conjunto mínimo de informações de navegação, incluindo horário, status da solução, coordenadas, velocidade, curso e data.

Exemplo:

```text
$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A
```

Principais campos:

| Campo | Informação | Exemplo |
|---|---|---|
| 1 | Horário UTC | 123519 |
| 2 | Status da solução | A |
| 3 | Latitude | 4807.038 |
| 4 | Hemisfério da latitude | N |
| 5 | Longitude | 01131.000 |
| 6 | Hemisfério da longitude | E |
| 7 | Velocidade em nós | 022.4 |
| 8 | Curso sobre o solo | 084.4 |
| 9 | Data | 230394 |
| 10 | Variação magnética | 003.1 |
| 11 | Direção da variação magnética | W |

O campo de status indica a validade das informações:

- `A`: dados válidos.
- `V`: dados inválidos.

No firmware atual, a sentença RMC é utilizada para extrair a data, armazenada nos campos `day`, `month` e `year`.

A implementação ainda não utiliza os campos de velocidade, curso ou status da sentença RMC.

---

## Validação de checksum

As sentenças NMEA possuem um mecanismo de verificação de integridade baseado em XOR.

O checksum é calculado utilizando os caracteres compreendidos entre o identificador inicial `$` e o caractere `*`, sem incluir esses delimitadores.

O cálculo consiste em executar uma operação XOR entre todos os caracteres do conteúdo da sentença.

Exemplo conceitual:

```text
$GPGGA,123519,4807.038,N,01131.000,E*47
```

O checksum é representado por dois caracteres hexadecimais após o caractere `*`.

O firmware implementa esse processo através das funções:

- `gnss_calculate_checksum()`
- `gnss_ascii_to_int()`
- `gnss_validate_checksum()`

A função `gnss_calculate_checksum()` percorre o conteúdo da sentença e realiza operações XOR entre os bytes.

A função `gnss_ascii_to_int()` converte caracteres hexadecimais para valores numéricos.

Por fim, `gnss_validate_checksum()` compara o checksum recebido com o valor calculado.

Caso os valores sejam diferentes, a sentença é descartada.

Esse mecanismo permite identificar alterações e inconsistências nos dados recebidos durante a transmissão serial.

---

## Parser NMEA

O parser foi desenvolvido utilizando uma máquina de estados finitos, responsável por identificar o início de uma sentença, receber seus caracteres e reconhecer o encerramento da linha.

A estrutura `gnss_parser_t` mantém o estado atual da recepção, o índice de escrita, o buffer da sentença e a indicação de quadro completo.

### Estados do parser

| Estado | Responsabilidade |
|---|---|
| `GNSS_WAIT_START` | Aguarda o caractere `$` |
| `GNSS_RECEIVING` | Recebe os caracteres da sentença |
| `GNSS_WAIT_LF` | Aguarda o caractere de finalização `\n` |

O processamento começa quando o caractere `$` é identificado.

A partir desse momento, os bytes são armazenados no buffer interno até que o caractere `\r` seja recebido.

Em seguida, o parser aguarda `\n`, finalizando a sentença e habilitando a flag `frame_ready`.

A implementação também verifica o limite do buffer para evitar escrita além da capacidade disponível.

### Separação dos campos

Após a conclusão de uma sentença, a função `gnss_split_fields()` divide o conteúdo utilizando a vírgula como delimitador.

O caractere `$` é ignorado durante essa etapa.

Os campos são armazenados em um vetor de ponteiros para caracteres, permitindo acessar individualmente cada informação da sentença.

A identificação dos tipos de mensagem é realizada através das funções:

- `gnss_is_gga()`
- `gnss_is_rmc()`

Com base no identificador, o processamento é direcionado para a rotina correspondente.

### Conversão de coordenadas

As coordenadas NMEA não são transmitidas diretamente em graus decimais.

O formato utilizado é:

- Latitude: `DDMM.MMMM`
- Longitude: `DDDMM.MMMM`

Os dois ou três primeiros dígitos representam os graus, enquanto os demais representam os minutos.

Para converter os valores para graus decimais, é utilizada a seguinte expressão:

```text
Graus decimais = Graus + (Minutos / 60)
```

A função `gnss_nmea_to_decimal()` realiza essa conversão.

O hemisfério também é considerado durante o processamento:

- `N`: latitude positiva.
- `S`: latitude negativa.
- `E`: longitude positiva.
- `W`: longitude negativa.

Dessa forma, as coordenadas são disponibilizadas no formato decimal, facilitando sua utilização em aplicações de navegação, mapeamento e registro de trajetórias.

### Processamento temporal

O horário recebido na sentença GGA é interpretado pela função `gnss_parse_time()`.

O formato utilizado pelo NMEA é:

```text
hhmmss.sss
```

Os valores são separados e armazenados nos campos:

- `hour`
- `minute`
- `second`
- `millisecond`

A data é extraída da sentença RMC, que utiliza o formato:

```text
ddmmyy
```

Os valores são armazenados nos campos:

- `day`
- `month`
- `year`

O firmware mantém essas informações separadas na estrutura de dados GNSS.

---

## Estrutura de dados GNSS

As informações processadas são armazenadas na estrutura `gnss_data_t`.

Entre os campos utilizados estão:

| Campo | Descrição |
|---|---|
| `latitude` | Latitude em graus decimais |
| `longitude` | Longitude em graus decimais |
| `altitude` | Altitude recebida pela sentença GGA |
| `satellites` | Quantidade de satélites utilizados |
| `fix` | Qualidade do posicionamento |
| `hdop` | Indicador de precisão horizontal |
| `hour` | Hora UTC |
| `minute` | Minuto UTC |
| `second` | Segundo UTC |
| `millisecond` | Milissegundos |
| `day` | Dia |
| `month` | Mês |
| `year` | Ano |
| `valid` | Indicador de validade dos dados |

A estrutura é atualizada durante o processamento das sentenças válidas.

O acesso aos dados é disponibilizado através da função `gnss_get_data()`, que copia o conteúdo da estrutura interna para a estrutura fornecida pelo usuário.

---

# Integração com FreeRTOS

O firmware utiliza FreeRTOS para separar as atividades de aquisição GNSS e armazenamento de dados em tarefas independentes.

Essa organização permite que a recepção e o processamento das informações de posicionamento ocorram continuamente, enquanto outra tarefa realiza o registro periódico dos dados no cartão SD.

## GNSS_Task

A tarefa `GNSS_Task` é responsável pela aquisição e processamento contínuo das informações provenientes do receptor GNSS.

Durante sua inicialização, executa `gnss_init()`, responsável por inicializar o parser e configurar a recepção UART através de DMA.

Em seguida, a tarefa entra em um loop contínuo, executando `gnss_process()` para verificar e processar os novos bytes recebidos pelo DMA.

Entre cada execução, é utilizado `osDelay(1)`, estabelecendo um intervalo de 1 ms entre as verificações.

Essa abordagem permite manter o processamento das sentenças NMEA independente da rotina de armazenamento.

## DataLoggerTask

A tarefa `DataLoggerTask` é responsável pelo gerenciamento do arquivo de log e pelo registro periódico das informações GNSS.

Durante a inicialização, a tarefa tenta abrir o sistema de armazenamento através de `Logger_Open()`.

Caso a operação falhe, novas tentativas são realizadas com intervalo de 1000 ms, até que o logger esteja disponível.

Após a inicialização, a tarefa executa continuamente as seguintes operações:

1. Consulta os dados GNSS através de `gnss_get_data()`.
2. Verifica o indicador de validade `data.valid`.
3. Formata as informações de posicionamento utilizando `snprintf()`.
4. Encaminha a string formatada para `Logger_Write()`.
5. Verifica o resultado da operação de escrita.
6. Aguarda 1000 ms antes de realizar uma nova leitura.

O registro é realizado somente quando os dados GNSS estão marcados como válidos.

### Formato dos registros

Os dados são organizados em uma string contendo informações temporais e de posicionamento.

O formato utilizado é:

```text
YYMMDD-HHMMSS,latitude,longitude,altitude
```

Exemplo ilustrativo:

```csv
261231-143025,-23.550520,-46.633308,760.50
```

Os campos registrados são:

| Campo | Descrição |
|---|---|
| Timestamp | Data e horário UTC fornecidos pelo GNSS |
| Latitude | Latitude em graus decimais |
| Longitude | Longitude em graus decimais |
| Altitude | Altitude fornecida pela sentença GGA, em metros |

A formatação utiliza seis casas decimais para latitude e longitude e duas casas decimais para altitude.

### Armazenamento periódico

O intervalo de execução da tarefa é definido através de `osDelay(1000)`, estabelecendo uma periodicidade nominal de um segundo.

Quando a operação `Logger_Write()` é concluída com sucesso, é apresentada a mensagem:

```text
SD: escrita OK
```

Em caso de falha:

```text
SD: erro escrita
```

Essas mensagens permitem acompanhar o resultado das operações de armazenamento através da interface serial de depuração.

## Integração entre GNSS e Logger

A comunicação entre as tarefas ocorre através da estrutura `gnss_data_t`.

A tarefa GNSS atualiza os dados durante o processamento das sentenças recebidas, enquanto a tarefa de armazenamento consulta uma cópia dessas informações através de `gnss_get_data()`.

Dessa forma, os módulos mantêm suas responsabilidades separadas:

- `GNSS_Task`: aquisição e processamento das informações de posicionamento.
- `DataLoggerTask`: consulta, formatação e armazenamento dos dados.
- `Logger`: gerenciamento das operações de escrita.
- `FatFs`: gerenciamento do sistema de arquivos.
- `SD Driver`: comunicação física com o cartão SD através de SPI.

Essa arquitetura permite integrar aquisição e armazenamento sem concentrar todas as operações em uma única tarefa.

O resultado é um sistema capaz de registrar periodicamente informações de posicionamento GNSS em um arquivo de armazenamento não volátil.

---

# Validação e testes

O desenvolvimento contempla a verificação individual das camadas de comunicação, armazenamento e aquisição de dados.

### Driver SD e SPI

- Inicialização do cartão SD.
- Identificação de cartões SDSC e SDHC.
- Comunicação através da interface SPI.
- Leitura de blocos de 512 bytes.
- Escrita de blocos de 512 bytes.
- Verificação das respostas dos comandos.
- Tratamento de timeout e indisponibilidade.

### FatFs e Logger

- Montagem do sistema de arquivos.
- Criação e abertura de arquivos.
- Posicionamento de escrita no final do arquivo.
- Criação automática do cabeçalho em arquivos vazios.
- Escrita de informações.
- Verificação da quantidade de bytes escritos.
- Sincronização e fechamento do arquivo.

### GNSS

- Recepção serial utilizando DMA.
- Identificação do início e fim das sentenças.
- Tratamento de wrap-around do buffer DMA.
- Validação do checksum NMEA.
- Identificação das sentenças GGA e RMC.
- Separação dos campos das mensagens.
- Conversão de coordenadas para graus decimais.
- Extração de informações temporais.
- Identificação da qualidade do fix.

### FreeRTOS

- Execução independente da tarefa GNSS.
- Execução periódica da tarefa de armazenamento.
- Inicialização do logger com tentativas de recuperação.
- Integração entre aquisição GNSS e registro de dados.
- Verificação do resultado das operações de escrita.

---

# Desenvolvimento

O projeto foi desenvolvido de maneira modular, separando as responsabilidades de comunicação, aquisição, processamento e armazenamento.

A implementação do driver SD permite controlar diretamente a comunicação com o cartão, enquanto o FatFs fornece uma camada de abstração para manipulação de arquivos.

O módulo Logger simplifica as operações de armazenamento, evitando que as demais partes da aplicação precisem manipular diretamente as funções do sistema de arquivos.

O módulo GNSS utiliza DMA para reduzir a necessidade de processamento individual de cada byte durante a recepção serial. Os dados recebidos são posteriormente interpretados por um parser baseado em máquina de estados.

A integração com FreeRTOS permite executar as atividades de aquisição e armazenamento em tarefas distintas, mantendo a organização e a separação de responsabilidades do firmware.

Essa estrutura facilita a manutenção, a identificação de falhas e a possibilidade de reutilização dos componentes em outras aplicações embarcadas.

---

# Tecnologias

- Linguagem C
- STM32 HAL
- STM32
- UART
- DMA
- SPI
- Cartão SD
- Protocolo SD
- FatFs
- NMEA 0183
- GNSS
- FreeRTOS
- Máquina de estados finitos
- Processamento de dados
- Sistemas embarcados

---

# Projeto principal

A implementação integrada ao sistema completado do robô está disponível no projeto:

Teiú - Mobile Robot

Este repositório reúne os módulos de aquisição GNSS e armazenamento de dados desenvolvidos para aplicações embarcadas.

O objetivo é disponibilizar uma implementação organizada de comunicação com dispositivos externos, interpretação de protocolos seriais e gerenciamento de armazenamento não volátil.

O projeto permite explorar diferentes camadas do desenvolvimento de firmware, desde a comunicação direta com periféricos até a abstração de sistemas de arquivos e processamento de informações de navegação.

---

# Contexto

Este projeto integra o desenvolvimento do robô móvel Teiú, desenvolvido como um projeto de engenharia/TCC.