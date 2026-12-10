#include <modengine.h>

static void append_text(char **out, const char *text) {
  while (*text) *(*out)++ = *text++;
}

static void append_int(char **out, int value) {
  char digits[10];
  int count = 0;
  unsigned int magnitude = (unsigned int)value;
  if (value < 0) {
    *(*out)++ = '-';
    magnitude = 0u - magnitude;
  }
  do {
    digits[count++] = '0' + magnitude % 10;
    magnitude /= 10;
  } while (magnitude);
  while (count) *(*out)++ = digits[--count];
}

static int whole_coordinate(float value) {
  if (value != value) return 0;
  if (value > 999999.0f) return 999999;
  if (value < -999999.0f) return -999999;
  return (int)value;
}

static void draw_debug_overlay(void) {
  char line[96];
  char *out = line;
  append_text(&out, "VM DEBUG | frame ");
  append_int(&out, mod_currentFrame());
  *out = '\0';
  mod_drawText(line, -0.9f, 0.85f, 16);

  mod_optional_int camera;
  mod_getActiveCamera(&camera, 0);
  if (!camera.present || !mod_gameobjExists(camera.value)) {
    mod_drawText("Camera: unavailable", -0.9f, 0.77f, 16);
    return;
  }

  out = line;
  append_text(&out, "Camera ID: ");
  append_int(&out, camera.value);
  *out = '\0';
  mod_drawText(line, -0.9f, 0.77f, 16);

  mod_vec3 position;
  mod_getGameObjectPos(&position, camera.value, 1, "world");
  out = line;
  append_text(&out, "Camera XYZ (whole units): ");
  append_int(&out, whole_coordinate(position.x));
  append_text(&out, ", ");
  append_int(&out, whole_coordinate(position.y));
  append_text(&out, ", ");
  append_int(&out, whole_coordinate(position.z));
  *out = '\0';
  mod_drawText(line, -0.9f, 0.69f, 16);
}
