# Airport Wind

O vento da pista em ecrã inteiro.

[English](README.md) · **Português** · [Descarregar](download) · [Manual em PDF](manual/Airport-Wind-Manual-PT.pdf)

![Airport Wind](images/cover.png)

## Instalar e usar, em resumo

1. Descarrega [`Airport-Wind.exe`](download/Airport-Wind.exe?raw=true) e abre-o. Não precisa de instalação.
2. Para ele seguir o aeroporto em que estás ligado, copia [`Airport-Wind.dll`](download/Airport-Wind.dll?raw=true) para a pasta **Plugins** da tua vACC e liga-o em **OTHER SET** > **Plug-ins...** > **Load**.

## Introdução

### O que é

O **Airport Wind** é um programa de Windows que mostra o vento em cada parte da pista, o QNH, o QFE e o RVR. Fica bem num segundo ecrã.

### Para que serve

- Ver o vento, o QNH e o RVR de longe.
- Avisar que a pista está ocupada.

### O que é preciso

- Windows 10 ou 11 e ligação à internet.
- O EuroScope 3.2 só é preciso para seguir o teu aeroporto sozinho.

## Instalar

### O que há para descarregar

Está tudo na página do projeto, na pasta [`download`](download). Escolhe **um** destes ficheiros:

| Ficheiro | Para que serve |
|---|---|
| [`Airport-Wind-Setup.exe`](download/Airport-Wind-Setup.exe?raw=true) | Instalador. É a maneira mais fácil. |
| [`Airport-Wind.zip`](download/Airport-Wind.zip?raw=true) | Tudo numa pasta, com este manual e as licenças. |
| [`Airport-Wind.exe`](download/Airport-Wind.exe?raw=true) | O programa. Não precisa de instalação. |
| [`Airport-Wind.html`](download/Airport-Wind.html?raw=true) | O mesmo, para abrir no browser. |
| [`Airport-Wind.dll`](download/Airport-Wind.dll?raw=true) | Plugin pequeno que diz ao programa em que aeroporto estás. |

### Passo a passo

1. Abre **Airport-Wind-Setup.exe** e carrega em **Install**, ou descarrega só o **Airport-Wind.exe** para onde quiseres.
2. Se o Windows disser «O Windows protegeu o PC», clica em **Mais informações** e depois em **Executar mesmo assim**: o programa não tem uma assinatura paga.
3. Para ele seguir o teu aeroporto, copia **Airport-Wind.dll** para a pasta **Plugins** da tua vACC e liga-o em **OTHER SET** > **Plug-ins...** > **Load**.

### Tirar

Apaga a pasta do programa, ou usa **Desinstalar** nas aplicações do Windows. Não mexe nos ficheiros do EuroScope.

## A janela

### O visor em modo normal

![O visor em modo normal](images/w-day-numbered.png)

| N.º | O que é |
|---|---|
| **1** | Aeroporto: clica para escolher outro. |
| **2** | METAR. |
| **3** | Separadores: **MAIN**, **HIST**, **MET**, **RWY** e **LVO**. |
| **4** | Vento em cada ponta e no meio da pista. |
| **5** | Pista. Clica para a ver do outro lado. |
| **6** | QNH e QFE. |
| **7** | Botão do modo noite. |
| **8** | Botão do aviso **PISTA OCUPADA**. |

### O modo noite

![O modo noite](images/w-night-numbered.png)

### O aviso de pista ocupada

![O aviso de pista ocupada](images/w-daypo-numbered.png)

## Passo a passo

### Usar

1. Abre o **Airport-Wind.exe**. Enche o ecrã onde está o rato.
2. O aeroporto é o do teu indicativo. Num centro, é o primeiro que pedires com `.QD`.
3. <kbd>F11</kbd>, <kbd>Esc</kbd> ou duplo clique num sítio vazio passa a janela e volta.

### Modo noite

1. Carrega em **Night**, ou na tecla <kbd>N</kbd>. Outra vez volta ao normal.

### Pista ocupada

1. Quando o follow me vai inspecionar a pista, carrega no botão cinzento à esquerda ou na tecla <kbd>O</kbd>.
2. O aviso tapa o visor. Clica nele para o tirar.

> [!NOTE]
> A **PISTA OCUPADA** só se liga e desliga à mão. Aterragens e descolagens não a ligam.

## Se algo correr mal

| Problema | O que fazer |
|---|---|
| O Windows não deixa abrir o ficheiro. | Botão direito no ficheiro > **Propriedades** > visto em **Desbloquear** > **OK**. |
| Mostra outro aeroporto. | Clica no nome do aeroporto e escolhe **Automatic**, ou o que quiseres. |

Se nada disto resolver, abre um **Issue** na página do projeto (https://github.com/pmlgdfp/Airport-Wind/issues).

## Código

O programa está em [`src`](src) (`python3 build.py` faz o `.exe` e o `.html`, com `pip install ziglang`) e o plugin pequeno em [`plugin`](plugin).

## Licença

GPL-3.0: [LICENSE](LICENSE). O trabalho de outras pessoas está em [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Só para simulação de voo.
