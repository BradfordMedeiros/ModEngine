/* Guest C API header loaded as a runtime resource. */
#ifndef MODENGINE_C_API_H
#define MODENGINE_C_API_H

typedef struct { float x, y; } mod_vec2;
typedef struct { float x, y, z; } mod_vec3;
typedef struct { float x, y, z, w; } mod_vec4;
typedef struct { float x, y, z, w; } mod_quat;
typedef struct { int present; int value; } mod_optional_int;
typedef struct { int present; unsigned int value; } mod_optional_uint;
typedef struct { int present; float value; } mod_optional_float;
typedef struct {
  int id;
  int mask;
  mod_vec3 point;
  mod_quat normal;
} mod_raycast_hit;
typedef char mod_raycast_hit_layout_check[sizeof(mod_raycast_hit) == 36 ? 1 : -1];

void modprint(const char *format, ...);

// Registers are small storage locations in the RISC-V CPU. Here they communicate with the VM:
// - a0: API function ID going in; result coming back.
// - a1: address of the six-word argument array.
// - a7: syscall number (404 for an API call).
//
// mv copies a value into a register, li loads a number, and ecall hands control to the VM.
// After the call, mv %0, a0 copies the result into the C variable result.
// The sections after the assembly text describe:
// - "=r" (result): output written to a compiler-chosen register (%0).
// - "r" (id), "r" (args): inputs placed in compiler-chosen registers (%1 and %2).
// - "a0", "a1", "a7": registers modified by the assembly.
static unsigned long mod_api_call(unsigned long id, const unsigned long *args) {
  unsigned long result;
  __asm__ volatile (
      "mv a0, %1\nmv a1, %2\nli a7, 404\necall\nmv %0, a0"
      : "=r" (result) : "r" (id), "r" (args) : "a0", "a1", "a7");
  return result;
}

// a7 holds syscall number 405. ecall yields control to the VM; the script can resume later.
// The three sections are outputs, inputs, and modified registers. The first two are empty;
// "a7" tells the compiler that the assembly changes that register.
static void mod_yield(void) {
  __asm__ volatile ("li a7, 405\necall" : : : "a7");
}

static void mod_waitForEvent(const char *event) {
  unsigned long args[6] = {(unsigned long)event};
  (void)mod_api_call(80, args);
}

static void mod_sleep_script(const char *event) {
  unsigned long args[6] = {(unsigned long)event};
  (void)mod_api_call(86, args);
}

static void mod_sleep_any_events(const char *const *events, unsigned int count) {
  unsigned long args[6] = {(unsigned long)events, (unsigned long)count};
  (void)mod_api_call(88, args);
}

static void mod_waitForAnyEvents(const char *const *events, unsigned int count) {
  unsigned long args[6] = {(unsigned long)events, (unsigned long)count};
  (void)mod_api_call(81, args);
}

// Returns the required buffer length, or -1 if no event has triggered.
static int mod_getTriggeredEvent(char *buffer, unsigned long capacity) {
  unsigned long args[6] = {0};
  unsigned long result[2] = {(unsigned long)buffer, capacity};
  args[5] = (unsigned long)result;
  unsigned long word = mod_api_call(82, args);
  return (word & 1) ? (int)(word >> 1) : -1;
}

static int mod_isKeyDown(int key) {
  unsigned long args[6] = {(unsigned long)(unsigned int)key};
  return (int)mod_api_call(78, args);
}

static int mod_isMouseButtonDown(int button) {
  unsigned long args[6] = {(unsigned long)(unsigned int)button};
  return (int)mod_api_call(79, args);
}

static void mod_alert(const char *message) {
  unsigned long args[6] = {(unsigned long)message};
  (void)mod_api_call(70, args);
}

static unsigned long mod_api_float_bits(float value) {
  union { float f; unsigned int u; } bits;
  bits.f = value;
  return bits.u;
}

// realtime = 0 uses game time; realtime = 1 uses wall-clock time.
static void mod_waitForSeconds(float seconds, int realtime) {
  unsigned long args[6] = {mod_api_float_bits(seconds), (unsigned long)(unsigned int)realtime};
  (void)mod_api_call(83, args);
}

static void mod_sleep_seconds(float seconds, int realtime) {
  unsigned long args[6] = {mod_api_float_bits(seconds), (unsigned long)(unsigned int)realtime};
  (void)mod_api_call(87, args);
}

static void mod_publishEvent(const char *event) {
  unsigned long args[6] = {(unsigned long)event};
  (void)mod_api_call(84, args);
}

static void mod_drawText(const char *text, float left, float top, unsigned int font_size) {
  unsigned long args[6] = {(unsigned long)text, mod_api_float_bits(left),
                           mod_api_float_bits(top), font_size};
  (void)mod_api_call(71, args);
}
static float mod_api_float_value(unsigned int value) {
  union { float f; unsigned int u; } bits;
  bits.u = value;
  return bits.f;
}
static double mod_api_double_value(unsigned long value) {
  union { double f; unsigned long u; } bits;
  bits.u = value;
  return bits.f;
}

static int mod_rootSceneId(void) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(1, mod_args);
  return (int)(unsigned int)mod_word;
}

static int mod_listSceneId(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(2, mod_args);
  return (int)(unsigned int)mod_word;
}

static int mod_gameobjExists(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(3, mod_args);
  return (int)mod_word;
}

static int mod_groupId(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(4, mod_args);
  return (int)(unsigned int)mod_word;
}

static void mod_removeObjectById(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  (void)mod_api_call(5, mod_args);
}

static void mod_removeByGroupId(int group_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)group_id};
  (void)mod_api_call(6, mod_args);
}

static void mod_getParent(mod_optional_int *mod_result, int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(7, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_makeParent(int child_id, int parent_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)child_id, (unsigned long)(unsigned int)parent_id};
  (void)mod_api_call(8, mod_args);
}

static void mod_getGameObjectByName(mod_optional_int *mod_result, const char *name, int scene_id) {
  unsigned long mod_args[6] = {(unsigned long)name, (unsigned long)(unsigned int)scene_id};
  unsigned long mod_word = mod_api_call(9, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_getGameObjectPos(mod_vec3 *mod_result, int object_id, int world, const char *hint) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)(world != 0), (unsigned long)hint};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(10, mod_args);
}

static void mod_getGameObjectRotation(mod_quat *mod_result, int object_id, int world, const char *hint) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)(world != 0), (unsigned long)hint};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(11, mod_args);
}

static void mod_getGameObjectScale(mod_vec3 *mod_result, int object_id, int world) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)(world != 0)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(12, mod_args);
}

static void mod_setGameObjectPosition(int object_id, const mod_vec3 *position, int world, const char *hint) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)position, (unsigned long)(world != 0), (unsigned long)hint};
  (void)mod_api_call(13, mod_args);
}

static void mod_setGameObjectRot(int object_id, const mod_quat *rotation, int world, const char *hint) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)rotation, (unsigned long)(world != 0), (unsigned long)hint};
  (void)mod_api_call(14, mod_args);
}

static void mod_setGameObjectScale(int object_id, const mod_vec3 *scale, int world) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)scale, (unsigned long)(world != 0)};
  (void)mod_api_call(15, mod_args);
}

static void mod_getPhysicsVelocity(mod_vec3 *mod_result, int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(16, mod_args);
}

static void mod_setPhysicsVelocity(int object_id, const mod_vec3 *velocity) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)velocity};
  (void)mod_api_call(17, mod_args);
}

static void mod_applyImpulse(int object_id, const mod_vec3 *impulse) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)impulse};
  (void)mod_api_call(18, mod_args);
}

static void mod_applyImpulseRel(int object_id, const mod_vec3 *impulse) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)impulse};
  (void)mod_api_call(19, mod_args);
}

static void mod_clearImpulse(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  (void)mod_api_call(20, mod_args);
}

static void mod_applyForce(int object_id, const mod_vec3 *force) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)force};
  (void)mod_api_call(21, mod_args);
}

static void mod_applyTorque(int object_id, const mod_vec3 *torque) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)torque};
  (void)mod_api_call(22, mod_args);
}

static void mod_moveDefaultCameraAbs(const mod_vec3 *position) {
  unsigned long mod_args[6] = {(unsigned long)position};
  (void)mod_api_call(23, mod_args);
}

static void mod_setDefaultCameraRotation(const mod_quat *rotation) {
  unsigned long mod_args[6] = {(unsigned long)rotation};
  (void)mod_api_call(24, mod_args);
}

static void mod_moveRelative(mod_vec3 *mod_result, const mod_vec3 *position, const mod_quat *orientation, float distance) {
  unsigned long mod_args[6] = {(unsigned long)position, (unsigned long)orientation, mod_api_float_bits(distance)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(25, mod_args);
}

static void mod_moveRelativeVec(mod_vec3 *mod_result, const mod_vec3 *position, const mod_quat *orientation, const mod_vec3 *movement) {
  unsigned long mod_args[6] = {(unsigned long)position, (unsigned long)orientation, (unsigned long)movement};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(26, mod_args);
}

static void mod_orientationFromPos(mod_quat *mod_result, const mod_vec3 *from_position, const mod_vec3 *to_position) {
  unsigned long mod_args[6] = {(unsigned long)from_position, (unsigned long)to_position};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(27, mod_args);
}

static void mod_setFrontDelta(mod_quat *mod_result, const mod_quat *orientation, float delta_yaw, float delta_pitch, float delta_roll, float delta) {
  unsigned long mod_args[6] = {(unsigned long)orientation, mod_api_float_bits(delta_yaw), mod_api_float_bits(delta_pitch), mod_api_float_bits(delta_roll), mod_api_float_bits(delta)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(28, mod_args);
}

static void mod_positionToNdi(mod_vec3 *mod_result, const mod_vec3 *position, int viewport_index) {
  unsigned long mod_args[6] = {(unsigned long)position, (unsigned long)(unsigned int)viewport_index};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(29, mod_args);
}

static void mod_setUpdateDynamicBodiesPositionsBasedOnParent(int enabled) {
  unsigned long mod_args[6] = {(unsigned long)(enabled != 0)};
  (void)mod_api_call(30, mod_args);
}

static void mod_stopAnimation(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  (void)mod_api_call(31, mod_args);
}

static void mod_setAnimationPose(int object_id, const char *animation, float time) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)animation, mod_api_float_bits(time)};
  (void)mod_api_call(32, mod_args);
}

static void mod_clearAnimationPose(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  (void)mod_api_call(33, mod_args);
}

static void mod_animationLength(mod_optional_float *mod_result, int object_id, const char *animation) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)animation};
  unsigned long mod_word = mod_api_call(34, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = mod_api_float_value((unsigned int)(mod_word >> 1));
}

static void mod_stopClipById(int clip_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)clip_id};
  (void)mod_api_call(35, mod_args);
}

static double mod_timeSeconds(int realtime) {
  unsigned long mod_args[6] = {(unsigned long)(realtime != 0)};
  unsigned long mod_word = mod_api_call(36, mod_args);
  return mod_api_double_value(mod_word);
}

static double mod_timeElapsed(void) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(37, mod_args);
  return mod_api_double_value(mod_word);
}

static int mod_currentFrame(void) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(38, mod_args);
  return (int)(unsigned int)mod_word;
}

static void mod_setParticleState(int object_id, int on) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)(on != 0)};
  (void)mod_api_call(39, mod_args);
}

static void mod_createFixedConstraint(int object_id_one, int object_id_two) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id_one, (unsigned long)(unsigned int)object_id_two};
  (void)mod_api_call(40, mod_args);
}

static void mod_createPointConstraint(int object_id_one, int object_id_two) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id_one, (unsigned long)(unsigned int)object_id_two};
  (void)mod_api_call(41, mod_args);
}

static void mod_createHingeConstraint(int object_id_one, int object_id_two) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id_one, (unsigned long)(unsigned int)object_id_two};
  (void)mod_api_call(42, mod_args);
}

static void mod_physicsLayer(mod_optional_int *mod_result, int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(43, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_prefabId(mod_optional_int *mod_result, int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_word = mod_api_call(44, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setGlobalLight(int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  (void)mod_api_call(45, mod_args);
}

static void mod_applyVertexLighting(void) {
  unsigned long mod_args[6] = {0};
  (void)mod_api_call(46, mod_args);
}

static void mod_freeLine(int line_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)line_id};
  (void)mod_api_call(47, mod_args);
}

static void mod_bindTexture(unsigned int program, unsigned int texture_unit, unsigned int texture_id) {
  unsigned long mod_args[6] = {(unsigned long)program, (unsigned long)texture_unit, (unsigned long)texture_id};
  (void)mod_api_call(48, mod_args);
}

static void mod_unbindTexture(unsigned int program, unsigned int texture_unit) {
  unsigned long mod_args[6] = {(unsigned long)program, (unsigned long)texture_unit};
  (void)mod_api_call(49, mod_args);
}

static void mod_unloadShader(unsigned int shader) {
  unsigned long mod_args[6] = {(unsigned long)shader};
  (void)mod_api_call(50, mod_args);
}

static void mod_click(int button, int action) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)button, (unsigned long)(unsigned int)action};
  (void)mod_api_call(51, mod_args);
}

static void mod_moveMouse(const mod_vec2 *ndi) {
  unsigned long mod_args[6] = {(unsigned long)ndi};
  (void)mod_api_call(52, mod_args);
}

static void mod_setSoundPitch(int object_id, const float *pitch) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)pitch};
  (void)mod_api_call(53, mod_args);
}

static void mod_setSoundVolume(int object_id, const float *volume) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)volume};
  (void)mod_api_call(54, mod_args);
}

static void mod_getClipByName(mod_optional_int *mod_result, const char *name, int scene_id) {
  unsigned long mod_args[6] = {(unsigned long)name, (unsigned long)(unsigned int)scene_id};
  unsigned long mod_word = mod_api_call(55, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_playClipById(int clip_id, const float *volume) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)clip_id, (unsigned long)volume};
  (void)mod_api_call(56, mod_args);
}

static void mod_stopClip(const char *name, int scene_id) {
  unsigned long mod_args[6] = {(unsigned long)name, (unsigned long)(unsigned int)scene_id};
  (void)mod_api_call(57, mod_args);
}

static void mod_playClip(const char *name, int scene_id, const float *volume) {
  unsigned long mod_args[6] = {(unsigned long)name, (unsigned long)(unsigned int)scene_id, (unsigned long)volume};
  (void)mod_api_call(58, mod_args);
}

static void mod_getActiveCamera(mod_optional_int *mod_result, const int *viewport_index) {
  unsigned long mod_args[6] = {(unsigned long)viewport_index};
  unsigned long mod_word = mod_api_call(59, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setActiveCamera(const int *camera_id, const int *viewport_index) {
  unsigned long mod_args[6] = {(unsigned long)camera_id, (unsigned long)viewport_index};
  (void)mod_api_call(60, mod_args);
}

static void mod_getMainOctreeId(mod_optional_int *mod_result) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(61, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setVoxelLighting(int voxel_cell_width, const mod_vec3 *world_offset) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)voxel_cell_width, (unsigned long)world_offset};
  (void)mod_api_call(62, mod_args);
}

static void mod_sceneIdByName(mod_optional_int *mod_result, const char *name) {
  unsigned long mod_args[6] = {(unsigned long)name};
  unsigned long mod_word = mod_api_call(63, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static int mod_sceneNameById(char *mod_buffer, unsigned long mod_capacity, int scene_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)scene_id};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(64, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static int mod_getGameObjNameForId(char *mod_buffer, unsigned long mod_capacity, int object_id) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(65, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static void mod_shaderByName(mod_optional_uint *mod_result, const char *name) {
  unsigned long mod_args[6] = {(unsigned long)name};
  unsigned long mod_word = mod_api_call(66, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (unsigned int)(mod_word >> 1);
}

static void mod_getTextureSamplerId(mod_optional_uint *mod_result, const char *name) {
  unsigned long mod_args[6] = {(unsigned long)name};
  unsigned long mod_word = mod_api_call(67, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (unsigned int)(mod_word >> 1);
}

static void mod_getTextureSize(mod_vec2 *mod_result, const char *name) {
  unsigned long mod_args[6] = {(unsigned long)name};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(68, mod_args);
}

static void mod_moveCameraTo(int object_id, const mod_vec3 *position, const float *duration) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)position, (unsigned long)duration};
  (void)mod_api_call(69, mod_args);
}

static void mod_renameGameObject(int object_id, const char *name) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)object_id, (unsigned long)name};
  (void)mod_api_call(72, mod_args);
}

enum mod_attribute_type {
  MOD_ATTR_STRING = 1,
  MOD_ATTR_FLOAT = 2,
  MOD_ATTR_BOOL = 3,
  MOD_ATTR_VEC2 = 4,
  MOD_ATTR_VEC3 = 5,
  MOD_ATTR_VEC4 = 6,
};

typedef struct {
  const char *field;
  unsigned int type;
  unsigned int reserved;
  union {
    const char *string;
    float number;
    int boolean;
    float vector[4];
  } value;
} mod_attribute;
typedef char mod_attribute_layout_check[sizeof(mod_attribute) == 32 ? 1 : -1];

static void mod_attr_string(mod_attribute *attr, const char *field, const char *value) {
  attr->field = field; attr->type = MOD_ATTR_STRING; attr->value.string = value;
}
static void mod_attr_float(mod_attribute *attr, const char *field, float value) {
  attr->field = field; attr->type = MOD_ATTR_FLOAT; attr->value.number = value;
}
static void mod_attr_bool(mod_attribute *attr, const char *field, int value) {
  attr->field = field; attr->type = MOD_ATTR_BOOL; attr->value.boolean = value != 0;
}
static void mod_attr_vec2(mod_attribute *attr, const char *field, const mod_vec2 *value) {
  attr->field = field; attr->type = MOD_ATTR_VEC2;
  attr->value.vector[0] = value->x; attr->value.vector[1] = value->y;
}
static void mod_attr_vec3(mod_attribute *attr, const char *field, const mod_vec3 *value) {
  attr->field = field; attr->type = MOD_ATTR_VEC3;
  attr->value.vector[0] = value->x; attr->value.vector[1] = value->y; attr->value.vector[2] = value->z;
}
static void mod_attr_vec4(mod_attribute *attr, const char *field, const mod_vec4 *value) {
  attr->field = field; attr->type = MOD_ATTR_VEC4;
  attr->value.vector[0] = value->x; attr->value.vector[1] = value->y;
  attr->value.vector[2] = value->z; attr->value.vector[3] = value->w;
}

static void mod_makeObject(mod_optional_int *mod_result, int scene, const char *name,
                                       const mod_attribute *attributes, unsigned int count) {
  unsigned long args[6] = {(unsigned long)(unsigned int)scene, (unsigned long)name,
                           (unsigned long)attributes, count};
  unsigned long word = mod_api_call(73, args);
  mod_result->present = (int)(word & 1);
  mod_result->value = (int)(unsigned int)(word >> 1);
}
static void mod_setObjectAttr(int id, const mod_attribute *attribute) {
  unsigned long args[6] = {(unsigned long)(unsigned int)id, (unsigned long)attribute};
  (void)mod_api_call(74, args);
}

// Returns 1 when found and writes the result, otherwise returns 0.
// String attributes are copied into string_buffer when capacity is nonzero.
static int mod_getObjectAttr(int id, const char *field, mod_attribute *result,
                             char *string_buffer, unsigned long capacity) {
  unsigned long args[6] = {
      (unsigned long)(unsigned int)id,
      (unsigned long)field,
      (unsigned long)result,
      (unsigned long)string_buffer,
      capacity,
  };
  return (int)mod_api_call(85, args);
}

// Returns the number of IDs written. value and scene may be null; initialize value with mod_attr_*.
static unsigned int mod_getObjectsByAttr(int *results, unsigned int capacity,
                                         const char *field, const mod_attribute *value,
                                         const int *scene) {
  unsigned long args[6] = {(unsigned long)field, (unsigned long)value, (unsigned long)scene,
                           (unsigned long)results, capacity};
  return (unsigned int)mod_api_call(77, args);
}

// Writes up to capacity hits and returns the number written.
static unsigned int mod_raycast(mod_raycast_hit *mod_results, unsigned int capacity,
                                const mod_vec3 *position, const mod_quat *direction,
                                float max_distance, const int *mask) {
  unsigned long args[6] = {(unsigned long)position, (unsigned long)direction,
                           mod_api_float_bits(max_distance), (unsigned long)mask,
                           (unsigned long)mod_results, capacity};
  return (unsigned int)mod_api_call(75, args);
}

static int mod_drawLine(const mod_vec3 *from, const mod_vec3 *to,
                        const mod_vec4 *color) {
  unsigned long args[6] = {(unsigned long)from, (unsigned long)to,
                           (unsigned long)color};
  return (int)(unsigned int)mod_api_call(76, args);
}

#endif
