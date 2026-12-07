# ARTHUR - O Resgate de Isabele (Xbox 360, xsdk)
Suba TODOS os arquivos desta pasta na raiz do repositorio do GitHub (sem subpasta "source"; so a pasta .github/workflows/build.yml fica em pasta).
O workflow "Gerar XEX" usa o mesmo xsdk dos seus outros jogos e envia build/default.xex (artefato Arthur-Aurora).

Lobby (tela inicial, arte 122700): D-pad escolhe JOGAR / CONFIGURACOES / CONQUISTAS / SAIR, A ou Start confirma (configuracoes e conquistas mostram "EM BREVE").
JOGAR leva a tela "Criar Jogo / Entrar no Jogo" (arte 122703): D-pad escolhe, A ou Start confirma, B volta ao lobby. Criar Jogo comeca a aventura; Entrar no Jogo ainda mostra "EM BREVE". Animado: samambaias e plantas ao vento, correntes e lanterna balancando, brilho da lanterna, poeira na luz.
Comeco: Arthur acorda caido no acampamento (arte 122685), anda ate o cavaleiro sentado e aperta X para falar. Ele entrega 3 refrigerantes DOLY (arte 122686); depois X na porta leva para a caverna.
Pausa (Start, durante o jogo): menu "Pausado" (arte 122707) com Continuar / Configuracoes (EM BREVE) / Sair para o Menu. D-pad escolhe, A confirma, Start ou B continua.
Controles: analogico = mover | A pular | X atacar (com espada: alterna dois cortes; no acampamento: falar / abrir a porta) | LT investida da espada | Y ataque especial quando a barra vermelha estiver cheia | B bebe o refrigerante DOLY e cura 2 coracoes | direcional BAIXO agacha | RB corre | o slot visual de itens foi removido da tela | Back sai
Animacao de tecido: a camisa/calca do Arthur e a capa do esqueleto balancam sozinhas e se arrastam contra o movimento (blit_cloth / skel_draw em game.c).
Fogueiras (3 na caverna): perto de uma, X = sentar; os refrigerantes voltam para 3 e ela vira ponto de controle. A / B / X ou analogico para levantar.
Graveto (depois da cutscene do esqueleto): X = combo de 3 golpes (o 3o e a pancada forte) | Y = giro (acerta os dois lados, recarga de ~1,7 s) | no ar + X = mergulho (quica no inimigo)
Dash (RB): o esqueleto dropa uma chama roxa; ao passar perto ela entra no Arthur e libera o dash (RB = impulso rapido para frente, no chao ou no ar).
Musica de fundo: "Beneath the Fallen Throne" toca em laco desde o lobby (thread propria alimentando o xsdk_audio; volume em music_set_volume, padrao 0.7). Se o audio nao abrir, o jogo segue sem som e o motivo vai no log.
HUD: retrato do Arthur + barra vermelha = vida (uma divisoria por ponto; faixa clara escorre ao levar dano; pisca com vida baixa) + barra verde = folego (correr gasta; se esgotar so anda ate recuperar 30%). Ao receber os DOLY, a quantidade fica guardada internamente; aperte B para beber e recuperar 2 coracoes. O slot de itens nao aparece mais na tela. Ao equipar a espada lendaria, aparece uma terceira barra vermelha menor logo abaixo do HUD; ela carrega ao acertar NPCs e some quando a espada nao esta equipada. X executa combo de quatro cortes de espada, LT faz uma investida perfurante e Y consome a barra cheia para um ataque especial vermelho de alto dano.
Log do jogo: game:\default.log (o xsdk nomeia o log pelo .xex)

: game.c (jogo), sprites.c/.h (frames do Arthur embutidos), sprites2.c/.h (esqueleto mini boss, graveto e arco do golpe), sprites3.c/.h (frames do dash), sprites4.c/.h (garrafa DOLY), camp_bg.c/.h (fundo do acampamento 640x360), title_bg.c/.h (lobby), online_bg.c/.h (tela Criar Jogo / Entrar no Jogo), pause_bg.c/.h (menu de pausa), hud.c/.h (HUD de vida da arte 122683: moldura, barra vermelha de vida e barra verde de folego), music.c/.h + music_data.c (musica de fundo beneath_the_fallen_throne, ADPCM 32 kHz embutida; toca em laco do inicio ao fim, pelo xsdk_audio), font.h, main.c,
platform.h + platform_xbox360.c (video 720p e controle via xsdk).
Teste no PC sem tela: gcc -O2 -DTEST -o test game.c sprites.c sprites2.c sprites3.c sprites4.c inventory_cross.c camp_bg.c title_bg.c online_bg.c pause_bg.c music.c music_data.c skill_screen.c hud.c test_main.c -lm && ./test


## Ajustes do mapa e do miniboss
- Esqueleto miniboss reposicionado mais longe da entrada inicial.
- Nova passagem de retorno ao acampamento no extremo inicial da caverna.
- Portao de pedra fecha quando a cena/luta do esqueleto começa e abre apos derrota-lo.


## Ajuste do encontro com o esqueleto
- O esqueleto foi aproximado do ponto de encontro (tile 20), para ficar junto da área da cutscene.
- A cutscene começa a cerca de 96 px do esqueleto e centraliza a câmera entre Arthur e o miniboss, deixando os dois visíveis desde o início.
\n\n## Espada lendaria - combo e audio\n- Ao pegar a espada no chao, X encadeia quatro movimentos com rastros curvos luminosos e areas de acerto correspondentes.\n- LT continua sendo a investida perfurante; Y continua sendo o especial vermelho carregado.\n- Efeitos de corte, impacto e especial sao sintetizados no proprio motor de audio e misturados com a musica, sem arquivos externos.\n

## Substituicao do brutamontes pelo lobisomem
- Os quatro encontros do antigo brutamontes agora usam o lobisomem, com sprites de caminhada em 16 quadros e ataque de garrada em 16 quadros.
- A garrada tem arco de corte integrado nos quadros de ataque; o lobisomem persegue Arthur e ataca quando chega perto, com intervalo entre golpes.


## Chefe Golem da Caverna
- O Guardiao foi substituido pelo Golem em sprites pixel-art com ciclos de espera, salto e impacto.
- Ao entrar na arena, o portao de entrada fecha; a gaiola do lado oposto permanece fechada ate derrotar o chefe.
- O Golem alterna saltos entre os dois lados da arena, aterrissa com onda de choque e fica vulneravel durante a recuperacao.
- Abaixo de 12 pontos de vida, encurta a preparacao e aumenta a velocidade/alcance do impacto.
- Novos arquivos: sprites_golem.c/.h.


Atualizacao do chefe Golem (referencia: video enviado em 07/12/2026):
- O ciclo do chefe agora alterna entre salto para o outro lado da arena e queda com onda de choque.
- Novo soco frontal: prepara o punho, avanca e causa dano numa janela curta, depois recupera.
- Nova pancada lateral: desloca-se para um lado da arena, golpeia e gera poeira/pedras e impacto.
- Em fúria (menos de 12 HP), as preparacoes e intervalos ficam mais curtos e os ataques sao escolhidos com maior frequencia.
- A porta da arena fecha quando Arthur entra; as duas saidas sao liberadas ao derrotar o Golem.

## Arena do Golem — cutscene e grades
- Ao Arthur alcançar o meio da arena (tile 180), o controle é temporariamente bloqueado.
- As grades de ferro descem nas duas extremidades (tiles 170 e 189), com animação de fechamento e impacto.
- A câmera enquadra a arena; o Golem entra pelo lado direito, avança até sua posição de combate e aterrissa.
- A luta só começa após a entrada do Golem; então o controle retorna e a barra de vida aparece.
- Ao derrotar o Golem, as duas grades se abrem e a gaiola de Isabele é liberada.
- A arte de fundo da arena está incorporada em `boss_arena_bg.c` (RGB565) e o PNG original fica em `boss_arena_background.png`.


## Controles e HUD — cura no botao B
- B consome um DOLY e recupera ate 2 coracoes; nao consome se a vida ja estiver cheia.
- Direcional para baixo agacha; B nao agacha mais.
- Removido da HUD o slot em cruz e o contador visual de refrigerantes. A animacao de beber continua.

## Inventario dinamico
- Abra o menu de pausa com START e selecione INVENTARIO.
- O inventario lista somente itens realmente obtidos: DOLY (quantidade atual), graveto, espada e cristal do dash (quando desbloqueados).
- Coracoes coletados continuam sendo consumidos automaticamente para curar; nao aparecem como item guardado.
- No inventario, use o direcional para selecionar, A para usar o DOLY e B para voltar ao menu de pausa.
- A interface visual e `inventory_bg.png`; `inventory_bg.c/.h` contem a versao incorporada ao framebuffer. Inclua esses arquivos no projeto e mantenha `inventory_bg.c` no CMake.
