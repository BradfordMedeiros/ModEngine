#include <modengine.h>

int main(void) {
  int scene = mod_rootSceneId();
  modprint("root scene: %d\n", scene);

  mod_optional_int player;
  mod_getGameObjectByName(&player, "player", scene);
  if (player.present && mod_gameobjExists(player.value)) {
    mod_vec3 position;
    mod_getGameObjectPos(&position, player.value, 1, 0);
    modprint("found player: %d\n", player.value);
  }
  return 0;
}
