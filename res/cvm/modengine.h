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

static int mod_listSceneId(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(2, mod_args);
  return (int)(unsigned int)mod_word;
}

static int mod_gameobjExists(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(3, mod_args);
  return (int)mod_word;
}

static int mod_groupId(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(4, mod_args);
  return (int)(unsigned int)mod_word;
}

static void mod_removeObjectById(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(5, mod_args);
}

static void mod_removeByGroupId(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(6, mod_args);
}

static void mod_getParent(mod_optional_int *mod_result, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(7, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_makeParent(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(8, mod_args);
}

static void mod_getGameObjectByName(mod_optional_int *mod_result, const char *a, int b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)(unsigned int)b};
  unsigned long mod_word = mod_api_call(9, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_getGameObjectPos(mod_vec3 *mod_result, int a, int b, const char *c) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(b != 0), (unsigned long)c};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(10, mod_args);
}

static void mod_getGameObjectRotation(mod_quat *mod_result, int a, int b, const char *c) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(b != 0), (unsigned long)c};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(11, mod_args);
}

static void mod_getGameObjectScale(mod_vec3 *mod_result, int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(b != 0)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(12, mod_args);
}

static void mod_setGameObjectPosition(int a, const mod_vec3 *b, int c, const char *d) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b, (unsigned long)(c != 0), (unsigned long)d};
  (void)mod_api_call(13, mod_args);
}

static void mod_setGameObjectRot(int a, const mod_quat *b, int c, const char *d) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b, (unsigned long)(c != 0), (unsigned long)d};
  (void)mod_api_call(14, mod_args);
}

static void mod_setGameObjectScale(int a, const mod_vec3 *b, int c) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b, (unsigned long)(c != 0)};
  (void)mod_api_call(15, mod_args);
}

static void mod_getPhysicsVelocity(mod_vec3 *mod_result, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(16, mod_args);
}

static void mod_setPhysicsVelocity(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(17, mod_args);
}

static void mod_applyImpulse(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(18, mod_args);
}

static void mod_applyImpulseRel(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(19, mod_args);
}

static void mod_clearImpulse(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(20, mod_args);
}

static void mod_applyForce(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(21, mod_args);
}

static void mod_applyTorque(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(22, mod_args);
}

static void mod_moveDefaultCameraAbs(const mod_vec3 *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  (void)mod_api_call(23, mod_args);
}

static void mod_setDefaultCameraRotation(const mod_quat *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  (void)mod_api_call(24, mod_args);
}

static void mod_moveRelative(mod_vec3 *mod_result, const mod_vec3 *a, const mod_quat *b, float c) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b, mod_api_float_bits(c)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(25, mod_args);
}

static void mod_moveRelativeVec(mod_vec3 *mod_result, const mod_vec3 *a, const mod_quat *b, const mod_vec3 *c) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b, (unsigned long)c};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(26, mod_args);
}

static void mod_orientationFromPos(mod_quat *mod_result, const mod_vec3 *a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(27, mod_args);
}

static void mod_setFrontDelta(mod_quat *mod_result, const mod_quat *a, float b, float c, float d, float e) {
  unsigned long mod_args[6] = {(unsigned long)a, mod_api_float_bits(b), mod_api_float_bits(c), mod_api_float_bits(d), mod_api_float_bits(e)};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(28, mod_args);
}

static void mod_positionToNdi(mod_vec3 *mod_result, const mod_vec3 *a, int b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)(unsigned int)b};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(29, mod_args);
}

static void mod_setUpdateDynamicBodiesPositionsBasedOnParent(int a) {
  unsigned long mod_args[6] = {(unsigned long)(a != 0)};
  (void)mod_api_call(30, mod_args);
}

static void mod_stopAnimation(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(31, mod_args);
}

static void mod_setAnimationPose(int a, const char *b, float c) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b, mod_api_float_bits(c)};
  (void)mod_api_call(32, mod_args);
}

static void mod_clearAnimationPose(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(33, mod_args);
}

static void mod_animationLength(mod_optional_float *mod_result, int a, const char *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  unsigned long mod_word = mod_api_call(34, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = mod_api_float_value((unsigned int)(mod_word >> 1));
}

static void mod_stopClipById(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(35, mod_args);
}

static double mod_timeSeconds(int a) {
  unsigned long mod_args[6] = {(unsigned long)(a != 0)};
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

static void mod_setParticleState(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(b != 0)};
  (void)mod_api_call(39, mod_args);
}

static void mod_createFixedConstraint(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(40, mod_args);
}

static void mod_createPointConstraint(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(41, mod_args);
}

static void mod_createHingeConstraint(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(42, mod_args);
}

static void mod_physicsLayer(mod_optional_int *mod_result, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(43, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_prefabId(mod_optional_int *mod_result, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_word = mod_api_call(44, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setGlobalLight(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(45, mod_args);
}

static void mod_applyVertexLighting(void) {
  unsigned long mod_args[6] = {0};
  (void)mod_api_call(46, mod_args);
}

static void mod_freeLine(int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  (void)mod_api_call(47, mod_args);
}

static void mod_bindTexture(unsigned int a, unsigned int b, unsigned int c) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b, (unsigned long)c};
  (void)mod_api_call(48, mod_args);
}

static void mod_unbindTexture(unsigned int a, unsigned int b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b};
  (void)mod_api_call(49, mod_args);
}

static void mod_unloadShader(unsigned int a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  (void)mod_api_call(50, mod_args);
}

static void mod_click(int a, int b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(51, mod_args);
}

static void mod_moveMouse(const mod_vec2 *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  (void)mod_api_call(52, mod_args);
}

static void mod_setSoundPitch(int a, const float *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(53, mod_args);
}

static void mod_setSoundVolume(int a, const float *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(54, mod_args);
}

static void mod_getClipByName(mod_optional_int *mod_result, const char *a, int b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)(unsigned int)b};
  unsigned long mod_word = mod_api_call(55, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_playClipById(int a, const float *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(56, mod_args);
}

static void mod_stopClip(const char *a, int b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)(unsigned int)b};
  (void)mod_api_call(57, mod_args);
}

static void mod_playClip(const char *a, int b, const float *c) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)(unsigned int)b, (unsigned long)c};
  (void)mod_api_call(58, mod_args);
}

static void mod_getActiveCamera(mod_optional_int *mod_result, const int *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  unsigned long mod_word = mod_api_call(59, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setActiveCamera(const int *a, const int *b) {
  unsigned long mod_args[6] = {(unsigned long)a, (unsigned long)b};
  (void)mod_api_call(60, mod_args);
}

static void mod_getMainOctreeId(mod_optional_int *mod_result) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(61, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void mod_setVoxelLighting(int a, const mod_vec3 *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
  (void)mod_api_call(62, mod_args);
}

static void mod_sceneIdByName(mod_optional_int *mod_result, const char *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  unsigned long mod_word = mod_api_call(63, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static int mod_sceneNameById(char *mod_buffer, unsigned long mod_capacity, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(64, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static int mod_getGameObjNameForId(char *mod_buffer, unsigned long mod_capacity, int a) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(65, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static void mod_shaderByName(mod_optional_uint *mod_result, const char *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  unsigned long mod_word = mod_api_call(66, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (unsigned int)(mod_word >> 1);
}

static void mod_getTextureSamplerId(mod_optional_uint *mod_result, const char *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  unsigned long mod_word = mod_api_call(67, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (unsigned int)(mod_word >> 1);
}

static void mod_getTextureSize(mod_vec2 *mod_result, const char *a) {
  unsigned long mod_args[6] = {(unsigned long)a};
  mod_args[5] = (unsigned long)mod_result;
  (void)mod_api_call(68, mod_args);
}

static void mod_moveCameraTo(int a, const mod_vec3 *b, const float *c) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b, (unsigned long)c};
  (void)mod_api_call(69, mod_args);
}

static void mod_renameGameObject(int a, const char *b) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)a, (unsigned long)b};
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
