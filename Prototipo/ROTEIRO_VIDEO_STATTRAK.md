# Fala do vídeo — StatTrak físico pro CS2 (Arduino + Python)

> As linhas entre colchetes são o que aparece na tela, não precisa ler.

**[TELA: o display ligado em cima da mesa, mostrando o número laranja]**

Isso aqui é um StatTrak de verdade. No CS2, a arma StatTrak tem um visor que conta os kills
feitos com ela. Eu tirei esse visor do jogo e coloquei na mesa: um Arduino Uno com uma tela TFT
de 2.4 polegadas mostrando o total de kills da minha conta, atualizado ao vivo enquanto eu jogo.
São duas partes: um script em Python que roda no PC e descobre o número, e um firmware em C++
no Arduino que só desenha esse número na tela.

**[TELA: diagrama simples ou só falar apontando — CS2 → Python → USB → Arduino → tela]**

O fluxo é esse: o CS2 manda o estado da partida pro Python, o Python consulta a Steam, calcula
o total e manda pela USB, e o Arduino mostra. O contrato entre os dois é bem simples: um número
por linha, a 9600 baud. Por isso o Arduino não sabe nada de CS, e dá pra trocar a tela sem
mexer no Python.

## O Python — `total_kills.py`

**[TELA: total_kills.py aberto, linha 53]**

O número vem de duas fontes. A primeira é a API da Steam, na função `buscar_total_kills`, na
linha 53: ela pega o `total_kills` oficial da conta. O problema é que a Steam só atualiza esse
número um tempo depois que a partida acaba, às vezes mais de 10 minutos. Se eu usasse só ela,
o contador ficaria parado o jogo inteiro.

**[TELA: linha 244, criar_handler / do_POST]**

A segunda fonte é o Game State Integration, o GSI, que é um recurso oficial do CS2. Com um
arquivo de configuração na pasta do jogo, o CS2 faz um POST em JSON pro meu PC toda vez que
algo muda na partida. O script sobe um servidor HTTP na porta 3000, na linha 264, numa thread
separada, e o `do_POST` da linha 246 recebe esses dados.

**[TELA: linha 77, registrar_kills_gsi]**

A ideia central é juntar as duas: o display mostra o total da Steam mais os kills
"pendentes", que são os que eu já fiz mas a Steam ainda não contou. Isso é o `valor_display`,
na linha 149. Os pendentes sobem no `registrar_kills_gsi`, na linha 77: ele compara os kills
da partida com a última leitura e soma só a diferença. Se o número cai, é porque começou uma
partida nova, e aí soma o valor inteiro, na linha 87. Kill de aquecimento é ignorado, na linha
81, porque a Steam também não conta. E só modo competitivo entra, na linha 79.

**[TELA: linha 164]**

Na linha 164 tem outro detalhe: quando eu morro e fico espectando, o GSI manda os dados do
jogador que eu estou assistindo. Então, se o steamid do jogador não bate com o meu, eu ignoro.
Sem isso, o contador subia com os kills dos outros.

**[TELA: linha 119, aplicar_atualizacao_steam]**

Quando a Steam finalmente atualiza, o `aplicar_atualizacao_steam`, na linha 119, desconta dos
pendentes o quanto ela subiu. Assim o número na tela não pula e não conta nada duas vezes. A
Steam é consultada a cada 60 segundos, no `loop_steam`, na linha 283.

**[TELA: linha 94 e linha 132]**

E se eu jogar um modo que a Steam não conta? Os pendentes ficariam presos pra sempre. Pra isso
tem o timeout: o `atualizar_fase_partida`, na linha 94, percebe quando a partida acaba, e o
`checar_timeout`, na linha 132, zera os pendentes se a Steam não sincronizar em 30 minutos.
Esse relógio só começa no fim da partida, nunca no meio. Isso veio de um bug real: numa partida
longa, o timeout disparava no meio do jogo e o contador voltava pra trás.

**[TELA: linha 207, classe Contexto]**

Como o servidor GSI e o loop da Steam rodam em threads diferentes, tudo passa pela classe
`Contexto`, na linha 207, com um lock. Ela também só manda pro Arduino quando o valor muda, e
salva o estado num `state.json`, de forma atômica, na linha 187. Se eu fechar o script no meio
de uma partida, os pendentes não se perdem.

## O Arduino — `StatTrak_TFT.ino`

**[TELA: StatTrak_TFT.ino, linha 225, loop]**

No Arduino, o `loop` da linha 225 é curto: lê uma linha da serial, converte pra número e chama
o `mostrarKills`. Todo o resto do código é visual.

**[TELA: linha 47, FONTE_DIGITOS]**

Eu quis que ficasse parecido com o do jogo. Cada dígito é uma matriz de LEDs 5 por 7, como um
painel de LED. A fonte está na linha 47: cada dígito são 5 bytes, um por coluna, e cada bit é
um LED. Ela fica na memória flash com `PROGMEM`, porque o Uno só tem 2 KB de RAM. Os LEDs
apagados aparecem num laranja bem escuro, como no jogo.

**[TELA: linha 178, mostrarKills, e depois linha 111]**

O `mostrarKills`, na linha 178, sempre mostra 6 dígitos com zeros na frente, e só redesenha os
dígitos que mudaram, na linha 200. A animação de odômetro está no `desenharDigitoMatriz`, na
linha 111: o dígito antigo sobe e o novo entra por baixo, em 8 quadros. Cada linha de pixels é
montada num buffer e mandada de uma vez com `writePixels`, e é isso que deixa a animação fluida
no SPI do Uno.

**[TELA: cabeçalho, linhas 6 a 13, e de relance a protoboard]**

No hardware, a tela funciona com 3.3V e o Uno trabalha com 5V. Por isso cada pino de sinal
passa por um divisor de tensão de 1k e 2k, como está no comentário do topo.

**[TELA: sketch_sep30a.ino, rápido]**

Essa foi a primeira versão, com um LCD 16x2. Como o contrato da serial é o mesmo, troquei a
tela sem mudar nada no Python.

## Mostrando funcionando

**[TELA: terminal — `python total_kills.py --simular`]**

Pra testar sem abrir o jogo, tem o modo `--simular`. Ele manda POSTs falsos de GSI pro próprio
servidor: 1, 2 e 3 kills, e depois 1 de novo, simulando uma partida nova. Os pendentes vão pra
1, 2, 3 e depois 4, como esperado.

**[TELA: terminal — `python -m unittest test_total_kills`]**

A lógica toda também tem testes: aquecimento, espectador, partida nova, a Steam descontando os
pendentes, o caso do timeout na partida longa e a persistência. São 19 testes, todos passando.

**[TELA: `python total_kills.py` rodando + CS2 aberto + câmera no display]**

Agora rodando de verdade. O script conecta no Arduino e começa a receber o GSI. Entrei numa
partida, e quando eu faço um kill... **[TELA: o dígito rolando no display + log "Display -> ..."
no terminal]** o número sobe na hora, com a animação de odômetro, e no log aparece o total da
Steam mais os pendentes. Quando a partida acaba e a Steam sincroniza, os pendentes zeram e o
total continua o mesmo, só que agora vindo da Steam.

**[TELA: o display de novo, fechando]**

Então é isso: o Python junta a Steam e o GSI pra ter um número certo e em tempo real, e o
Arduino mostra esse número do jeito que aparece no jogo. O próximo passo é deixar ele plug and
play, pra funcionar sem precisar rodar script na mão.
