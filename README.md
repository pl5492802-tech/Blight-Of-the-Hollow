# ARTHUR - O Resgate de Isabele (Xbox 360, xsdk)
Suba TODOS os arquivos desta pasta na raiz do repositorio do GitHub (sem subpasta "source"; so a pasta .github/workflows/build.yml fica em pasta).
O workflow "Gerar XEX" usa o mesmo xsdk dos seus outros jogos e envia build/default.xex (artefato Arthur-Aurora).

Lobby (tela inicial, arte 122700): D-pad escolhe JOGAR / CONFIGURACOES / CONQUISTAS / SAIR, A ou Start confirma (configuracoes e conquistas mostram "EM BREVE").
JOGAR leva a tela "Criar Jogo / Entrar no Jogo" (arte 122703): D-pad escolhe, A ou Start confirma, B volta ao lobby. Criar Jogo comeca a aventura; Entrar no Jogo ainda mostra "EM BREVE". Animado: samambaias e plantas ao vento, correntes e lanterna balancando, brilho da lanterna, poeira na luz.
Comeco: Arthur acorda caido no acampamento (arte 122685), anda ate o cavaleiro sentado e aperta X para falar. Ele entrega 3 refrigerantes DOLY (arte 122686); depois X na porta leva para a caverna.
Pausa (Start, durante o jogo): menu "Pausado" (arte 122707) com Continuar / Configuracoes (EM BREVE) / Sair para o Menu. D-pad escolhe, A confirma, Start ou B continua.
Controles: analogico = mover | A pular | X atacar (com espada: alterna dois cortes; no acampamento: falar / abrir a porta) | LT investida da espada | Y ataque especial quando a barra vermelha estiver cheia | B agacha | RB corre | D-pad CIMA bebe o refrigerante DOLY (cura 2 coracoes; o item aparece no slot inferior da cruz do inventario, sem tutorial na tela) | Back sai
Animacao de tecido: a camisa/calca do Arthur e a capa do esqueleto balancam sozinhas e se arrastam contra o movimento (blit_cloth / skel_draw em game.c).
Fogueiras (3 na caverna): perto de uma, X = sentar; os refrigerantes voltam para 3 e ela vira ponto de controle. A / B / X ou analogico para levantar.
Graveto (depois da cutscene do esqueleto): X = combo de 3 golpes (o 3o e a pancada forte) | Y = giro (acerta os dois lados, recarga de ~1,7 s) | no ar + X = mergulho (quica no inimigo)
Dash (RB): o esqueleto dropa uma chama roxa; ao passar perto ela entra no Arthur e libera o dash (RB = impulso rapido para frente, no chao ou no ar).
Musica de fundo: "Beneath the Fallen Throne" toca em laco desde o lobby (thread propria alimentando o xsdk_audio; volume em music_set_volume, padrao 0.7). Se o audio nao abrir, o jogo segue sem som e o motivo vai no log.
HUD: retrato do Arthur + barra vermelha = vida (uma divisoria por ponto; faixa clara escorre ao levar dano; pisca com vida baixa) + barra verde = folego (correr gasta; se esgotar so anda ate recuperar 30%). Ao receber os DOLY, a moldura em cruz aparece no canto superior direito, com a garrafa no slot de baixo e a quantidade ao lado; o centro fica vazio e nao ha tutorial de uso na tela. Ao equipar a espada lendaria, aparece uma terceira barra vermelha menor logo abaixo do HUD; ela carrega ao acertar NPCs e some quando a espada nao esta equipada. X alterna dois cortes de espada, LT faz uma investida perfurante e Y consome a barra cheia para um ataque especial vermelho de alto dano.
Log do jogo: game:\default.log (o xsdk nomeia o log pelo .xex)

: game.c (jogo), sprites.c/.h (frames do Arthur embutidos), sprites2.c/.h (esqueleto mini boss, graveto e arco do golpe), sprites3.c/.h (frames do dash), sprites4.c/.h (garrafa DOLY), camp_bg.c/.h (fundo do acampamento 640x360), title_bg.c/.h (lobby), online_bg.c/.h (tela Criar Jogo / Entrar no Jogo), pause_bg.c/.h (menu de pausa), hud.c/.h (HUD de vida da arte 122683: moldura, barra vermelha de vida e barra verde de folego), music.c/.h + music_data.c (musica de fundo beneath_the_fallen_throne, ADPCM 32 kHz embutida; toca em laco do inicio ao fim, pelo xsdk_audio), font.h, main.c,
platform.h + platform_xbox360.c (video 720p e controle via xsdk).
Teste no PC sem tela: gcc -O2 -DTEST -o test game.c sprites.c sprites2.c sprites3.c sprites4.c inventory_cross.c camp_bg.c title_bg.c online_bg.c pause_bg.c music.c music_data.c skill_screen.c hud.c test_main.c -lm && ./test


## Ajustes do mapa e do miniboss
- Esqueleto miniboss reposicionado mais longe da entrada inicial.
- Nova passagem de retorno ao acampamento no extremo inicial da caverna.
- Portao de pedra fecha quando a cena/luta do esqueleto começa e abre apos derrota-lo.
