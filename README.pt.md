# Airport Wind

O vento da pista em ecrã inteiro.

[English](README.md) · **Português** · [Descarregar](https://github.com/pmlgdfp/Airport-Wind/releases/latest) · [Manual em PDF](manual/Airport-Wind-Manual-PT.pdf)

![Downloads](https://img.shields.io/github/downloads/pmlgdfp/Airport-Wind/total?label=downloads)

![Airport Wind](images/cover.png)

## Instalar e usar, em resumo

1. Descarrega [`Airport-Wind-Quick.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Quick.exe), fecha o EuroScope e dá-lhe dois cliques. Ele instala tudo sozinho.
2. O programa abre e fica no ambiente de trabalho. Segue sozinho o aeroporto em que estás ligado no EuroScope.
3. Sem instalar nada: descarrega só o [`Airport-Wind.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.exe) e abre-o.

Também há o instalador normal, o `.zip` e os ficheiros soltos: está tudo em [Instalar](#instalar).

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

Está tudo na página do projeto, nos [Releases](https://github.com/pmlgdfp/Airport-Wind/releases/latest). Escolhe **um** destes ficheiros:

| Ficheiro | Para que serve |
|---|---|
| [`Airport-Wind-Quick.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Quick.exe) | Rápido. Dois cliques e fica pronto: encontra o EuroScope, instala e liga. Com mais dois cliques, tira. |
| [`Airport-Wind-Setup.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Setup.exe) | Normal. Instalador em que escolhes a pasta. |
| [`Airport-Wind.zip`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.zip) | Tudo numa pasta, com este manual e as licenças. |
| [`Airport-Wind.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.exe) | O programa. Não precisa de instalação. |
| [`Airport-Wind.html`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.html) | O mesmo, para abrir no browser. |
| [`Airport-Wind.dll`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.dll) | Plugin pequeno que diz ao programa em que aeroporto estás. |

### Rápido

1. Fecha o EuroScope.
2. Dá dois cliques em **Airport-Wind-Quick.exe** e aceita o pedido de permissão do Windows. Se o Windows disser «O Windows protegeu o PC», clica em **Mais informações** e depois em **Executar mesmo assim**: o programa não tem uma assinatura paga.
3. Quando disser **Feito**, o programa abre. Fica no ambiente de trabalho e no menu Iniciar, e segue o aeroporto em que estás ligado no EuroScope.

> [!TIP]
> Para tirar, abre outra vez o **Airport-Wind-Quick.exe** e responde **Sim**. Se a vACC mandar um pacote novo e a ferramenta deixar de aparecer, abre-o também: volta a ligá-la.

### Normal e à mão

1. Abre **Airport-Wind-Setup.exe** e carrega em **Install**, ou descarrega só o **Airport-Wind.exe** para onde quiseres.
2. Para ele seguir o teu aeroporto, copia **Airport-Wind.dll** para a pasta **Plugins** da tua vACC e liga-o em **OTHER SET** > **Plug-ins...** > **Load**.

### Tirar

Abre outra vez o **Airport-Wind-Quick.exe** e responde **Sim**, ou usa **Desinstalar** nas aplicações do Windows.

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

Os instaladores estão em [`installer`](installer) (NSIS). O [`plugon.cpp`](installer/plugon.cpp) é o que liga os plugins nos perfis do EuroScope.

## Licença

GPL-3.0: [LICENSE](LICENSE). O trabalho de outras pessoas está em [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Só para simulação de voo.
