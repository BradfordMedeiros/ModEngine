#include <modengine.h>

/* Afterworld FPS: run to charge a kinetic jump, then launch forward and upward. */
#define RUN_SPEED 2.0f
#define CHARGE_SECONDS 0.75
#define BOOST_SPEED 16.0f
#define BOOST_UP 6.0f
#define JUMP_THRESHOLD 1.5f

static int starts_with(const char *text, const char *prefix) {
  while (*prefix) {
    if (*text++ != *prefix++) return 0;
  }
  return 1;
}

static float square_root(float value) {
  float estimate = value > 1.0f ? value : 1.0f;
  for (int i = 0; i < 10; ++i) estimate = 0.5f * (estimate + value / estimate);
  return estimate;
}

static void controlled_player(mod_optional_int *result) {
  result->present = 0;
  result->value = 0;
  mod_optional_int camera;
  mod_getActiveCamera(&camera, 0);
  if (!camera.present || !mod_gameobjExists(camera.value)) return;

  char name[64];
  if (mod_getGameObjNameForId(name, sizeof(name), camera.value) < 0 ||
      !starts_with(name, ">gen-player-camera-")) return;

  mod_optional_int player;
  mod_getParent(&player, camera.value);
  if (!player.present || !mod_gameobjExists(player.value)) return;
  *result = player;
}

int main(void) {
  int player_id = 0;
  int has_player = 0;
  int ready = 0;
  float previous_y = 0.0f;
  double charge = 0.0;
  double boosted_until = 0.0;
  double previous_time = mod_timeSeconds(0);

  modprint("[kinetic jump] script loaded; waiting for a player\n");
  for (;;) {
    mod_optional_int player;
    controlled_player(&player);
    double now = mod_timeSeconds(0);
    double dt = now - previous_time;
    previous_time = now;
    if (dt < 0.0 || dt > 0.25) dt = 0.0;

    if (!player.present) {
      has_player = 0;
      ready = 0;
      charge = 0.0;
      boosted_until = 0.0;
    } else {
      mod_vec3 velocity;
      mod_getPhysicsVelocity(&velocity, player.value);
      if (!has_player || player.value != player_id) {
        player_id = player.value;
        has_player = 1;
        ready = 0;
        charge = 0.0;
        boosted_until = 0.0;
        previous_y = velocity.y;
        modprint("[kinetic jump] player %d detected\n", player_id);
      }

      float speed_squared = velocity.x * velocity.x + velocity.z * velocity.z;
      if (!ready && speed_squared >= RUN_SPEED * RUN_SPEED &&
          velocity.y > -1.0f && velocity.y < 1.0f) {
        charge += dt;
        if (charge >= CHARGE_SECONDS) {
          ready = 1;
          modprint("[kinetic jump] READY - jump while running!\n");
        }
      }
      if (ready && previous_y <= JUMP_THRESHOLD && velocity.y > JUMP_THRESHOLD &&
          speed_squared >= RUN_SPEED * RUN_SPEED) {
        float speed = square_root(speed_squared);
        velocity.x += BOOST_SPEED * velocity.x / speed;
        velocity.z += BOOST_SPEED * velocity.z / speed;
        velocity.y += BOOST_UP;
        mod_setPhysicsVelocity(player.value, &velocity);
        ready = 0;
        charge = 0.0;
        boosted_until = now + 1.0;
        modprint("[kinetic jump] BOOST!\n");
      }
      previous_y = velocity.y;
    }
    if (!has_player)
      mod_drawText("KINETIC JUMP: WAITING FOR PLAYER", -0.9f, 0.75f, 16);
    else if (now < boosted_until)
      mod_drawText("KINETIC JUMP: BOOST!", -0.9f, 0.75f, 16);
    else if (ready)
      mod_drawText("KINETIC JUMP READY - JUMP!", -0.9f, 0.75f, 16);
    else
      mod_drawText("KINETIC JUMP: RUN TO CHARGE", -0.9f, 0.75f, 16);
    mod_yield();
  }
}
