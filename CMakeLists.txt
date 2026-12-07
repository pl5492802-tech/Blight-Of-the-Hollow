cmake_minimum_required(VERSION 3.25)
project(default C)
# o alvo se chama "default": gera build/default.xex (o workflow envia esse arquivo)
add_executable(default
  main.c game.c inventory_bg.c boss_arena_bg.c inventory_cross.c sprites.c sprites2.c sprites3.c sprites4.c sprites5.c sprites_bat.c sprites_spider.c sprites_wolf.c sprites_golem.c camp_bg.c title_bg.c online_bg.c pause_bg.c music.c music_data.c skill_screen.c hud.c platform_xbox360.c)
set_target_properties(default PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE .)
target_compile_options(default PRIVATE -O2 -Wall)
xsdk_add_xex(default NAME "Arthur")
