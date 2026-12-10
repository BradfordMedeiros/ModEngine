#include <modengine.h>

int main(void) {
  mod_vec3 position = {0.0f, 2.0f, -3.0f};
  mod_vec4 tint = {1.0f, 0.2f, 0.1f, 1.0f};
  mod_attribute attributes[3];
  mod_attr_string(&attributes[0], "mesh", "./res/models/box/crate.gltf");
  mod_attr_vec3(&attributes[1], "position", &position);
  mod_attr_vec4(&attributes[2], "tint", &tint);

  mod_optional_int object;
  mod_makeObject(&object, mod_rootSceneId(), "cvm-crate", attributes, 3);
  if (!object.present) {
    modprint("Could not create cvm-crate; the name may already exist.\n");
    return 1;
  }

  mod_vec4 new_tint = {0.2f, 0.8f, 1.0f, 1.0f};
  mod_attribute change;
  mod_attr_vec4(&change, "tint", &new_tint);
  mod_setObjectAttr(object.value, &change);
  modprint("Created cvm-crate: %d\n", object.value);
  return 0;
}
