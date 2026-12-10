#include <modengine.h>

static void get_entity(mod_optional_int *result, int player_index, int *entity_id) {
  (void)player_index;
  unsigned long mod_word = 33;
  *entity_id = (int)(unsigned int)(mod_word >> 1);
  result->present = (int)(mod_word & 1);
  result->value = (int)(unsigned int)(mod_word >> 1);
}

int main(void) {
  int entity_id = 0;
  mod_optional_int player;
  get_entity(&player, 0, &entity_id);
  if (entity_id != 16) {
    modprint("FAIL: entity id was %d\n", entity_id);
    return 11;
  }
  if (player.present != 1) {
    modprint("FAIL: present was %d\n", player.present);
    return 12;
  }
  if (player.value != 16) {
    modprint("FAIL: returned value was %d\n", player.value);
    return 13;
  }
  modprint("PASS: entity id %d, optional value %d\n", entity_id, player.value);
  return 0;
}
