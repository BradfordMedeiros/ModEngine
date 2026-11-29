#ifndef MODENGINE_C_API_H
#define MODENGINE_C_API_H

typedef struct { float x, y; } mod_vec2;
typedef struct { float x, y, z; } mod_vec3;
typedef struct { float x, y, z, w; } mod_quat;
typedef struct { int present, value; } mod_optional_int;
typedef struct { int present; unsigned int value; } mod_optional_uint;
typedef struct { int present; float value; } mod_optional_float;

void modprint(const char *format, ...);
void engine_print_i32(int value);

static unsigned long mod_api_call(unsigned long id, const unsigned long *args) {
  unsigned long result;
  __asm__ volatile (
      "mv a0, %1\nmv a1, %2\nli a7, 404\necall\nmv %0, a0"
      : "=r" (result) : "r" (id), "r" (args) : "a0", "a1", "a7");
  return result;
}

static void mod_yield(void) {
  __asm__ volatile ("li a7, 405\necall" : : : "a7");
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

#define MOD_TYPE_VOID void
#define MOD_TYPE_I32 int
#define MOD_TYPE_U32 unsigned int
#define MOD_TYPE_BOOL int
#define MOD_TYPE_FLOAT float
#define MOD_TYPE_DOUBLE double
#define MOD_TYPE_STRING const char *
#define MOD_TYPE_HINT const char *
#define MOD_TYPE_VEC2 mod_vec2
#define MOD_TYPE_VEC3 mod_vec3
#define MOD_TYPE_QUAT mod_quat
#define MOD_TYPE_OPT_I32 mod_optional_int
#define MOD_TYPE_OPT_FLOAT mod_optional_float
#define MOD_ARG_TYPE_OPT_I32 const int *
#define MOD_ARG_TYPE_OPT_FLOAT const float *
#define MOD_ARG_TYPE_I32 MOD_TYPE_I32
#define MOD_ARG_TYPE_U32 MOD_TYPE_U32
#define MOD_ARG_TYPE_BOOL MOD_TYPE_BOOL
#define MOD_ARG_TYPE_FLOAT MOD_TYPE_FLOAT
#define MOD_ARG_TYPE_STRING MOD_TYPE_STRING
#define MOD_ARG_TYPE_HINT MOD_TYPE_HINT
#define MOD_ARG_TYPE_VEC2 const mod_vec2 *
#define MOD_ARG_TYPE_VEC3 const mod_vec3 *
#define MOD_ARG_TYPE_QUAT const mod_quat *

#define MOD_PACK_I32(value) ((unsigned long)(unsigned int)(value))
#define MOD_PACK_U32(value) ((unsigned long)(value))
#define MOD_PACK_BOOL(value) ((unsigned long)((value) != 0))
#define MOD_PACK_FLOAT(value) mod_api_float_bits(value)
#define MOD_PACK_STRING(value) ((unsigned long)(value))
#define MOD_PACK_HINT(value) ((unsigned long)(value))
#define MOD_PACK_VEC2(value) ((unsigned long)(value))
#define MOD_PACK_VEC3(value) ((unsigned long)(value))
#define MOD_PACK_QUAT(value) ((unsigned long)(value))
#define MOD_PACK_OPT_I32(value) ((unsigned long)(value))
#define MOD_PACK_OPT_FLOAT(value) ((unsigned long)(value))

#define MOD_PREP_VOID
#define MOD_PREP_I32
#define MOD_PREP_U32
#define MOD_PREP_BOOL
#define MOD_PREP_FLOAT
#define MOD_PREP_DOUBLE
#define MOD_PREP_OPT_I32
#define MOD_PREP_OPT_U32
#define MOD_PREP_OPT_FLOAT
#define MOD_PREP_OPT_STRING unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity}; mod_args[5] = (unsigned long)mod_string_result;
#define MOD_PREP_VEC2 mod_args[5] = (unsigned long)mod_result;
#define MOD_PREP_VEC3 mod_args[5] = (unsigned long)mod_result;
#define MOD_PREP_QUAT mod_args[5] = (unsigned long)mod_result;
#define MOD_RETURN_VOID(value) do { (void)(value); return; } while (0)
#define MOD_RETURN_I32(value) return (int)(unsigned int)(value)
#define MOD_RETURN_U32(value) return (unsigned int)(value)
#define MOD_RETURN_BOOL(value) return (int)(value)
#define MOD_RETURN_FLOAT(value) return mod_api_float_value((unsigned int)(value))
#define MOD_RETURN_DOUBLE(value) return mod_api_double_value(value)
#define MOD_RETURN_VEC2(value) MOD_RETURN_VOID(value)
#define MOD_RETURN_VEC3(value) MOD_RETURN_VOID(value)
#define MOD_RETURN_QUAT(value) MOD_RETURN_VOID(value)
#define MOD_RETURN_OPT_I32(value) do { \
  mod_optional_int result = {(int)((value) & 1), (int)(unsigned int)((value) >> 1)}; \
  return result; \
} while (0)
#define MOD_RETURN_OPT_FLOAT(value) do { \
  mod_optional_float result = {(int)((value) & 1), mod_api_float_value((unsigned int)((value) >> 1))}; \
  return result; \
} while (0)
#define MOD_RETURN_OPT_U32(value) do { \
  mod_optional_uint result = {(int)((value) & 1), (unsigned int)((value) >> 1)}; \
  return result; \
} while (0)
#define MOD_RETURN_OPT_STRING(value) return ((value) & 1) ? (int)((value) >> 1) : -1

#define MOD_RESULT_VOID void
#define MOD_RESULT_I32 int
#define MOD_RESULT_U32 unsigned int
#define MOD_RESULT_BOOL int
#define MOD_RESULT_FLOAT float
#define MOD_RESULT_DOUBLE double
#define MOD_RESULT_VEC2 void
#define MOD_RESULT_VEC3 void
#define MOD_RESULT_QUAT void
#define MOD_RESULT_OPT_I32 mod_optional_int
#define MOD_RESULT_OPT_U32 mod_optional_uint
#define MOD_RESULT_OPT_FLOAT mod_optional_float
#define MOD_RESULT_OPT_STRING int
#define MOD_OUT_VOID
#define MOD_OUT_I32
#define MOD_OUT_U32
#define MOD_OUT_BOOL
#define MOD_OUT_FLOAT
#define MOD_OUT_DOUBLE
#define MOD_OUT_OPT_I32
#define MOD_OUT_OPT_U32
#define MOD_OUT_OPT_FLOAT
#define MOD_OUT_OPT_STRING char *mod_buffer, unsigned long mod_capacity,
#define MOD_OUT_VEC2 mod_vec2 *mod_result,
#define MOD_OUT_VEC3 mod_vec3 *mod_result,
#define MOD_OUT_QUAT mod_quat *mod_result,

#define MOD_CALL(ID, RET) MOD_PREP_##RET unsigned long mod_word = mod_api_call(ID, mod_args); MOD_RETURN_##RET(mod_word)
#define MOD_BIND0(ID, NAME, RET) \
  static MOD_RESULT_##RET mod_##NAME(void) { unsigned long mod_args[6] = {0}; MOD_CALL(ID, RET); }
#define MOD_BIND1(ID, NAME, RET, A) \
  static MOD_RESULT_##RET mod_##NAME(MOD_OUT_##RET MOD_ARG_TYPE_##A a) { \
    unsigned long mod_args[6] = {MOD_PACK_##A(a)}; MOD_CALL(ID, RET); }
#define MOD_BIND2(ID, NAME, RET, A, B) \
  static MOD_RESULT_##RET mod_##NAME(MOD_OUT_##RET MOD_ARG_TYPE_##A a, MOD_ARG_TYPE_##B b) { \
    unsigned long mod_args[6] = {MOD_PACK_##A(a), MOD_PACK_##B(b)}; MOD_CALL(ID, RET); }
#define MOD_BIND3(ID, NAME, RET, A, B, C) \
  static MOD_RESULT_##RET mod_##NAME(MOD_OUT_##RET MOD_ARG_TYPE_##A a, MOD_ARG_TYPE_##B b, MOD_ARG_TYPE_##C c) { \
    unsigned long mod_args[6] = {MOD_PACK_##A(a), MOD_PACK_##B(b), MOD_PACK_##C(c)}; MOD_CALL(ID, RET); }
#define MOD_BIND4(ID, NAME, RET, A, B, C, D) \
  static MOD_RESULT_##RET mod_##NAME(MOD_OUT_##RET MOD_ARG_TYPE_##A a, MOD_ARG_TYPE_##B b, MOD_ARG_TYPE_##C c, MOD_ARG_TYPE_##D d) { \
    unsigned long mod_args[6] = {MOD_PACK_##A(a), MOD_PACK_##B(b), MOD_PACK_##C(c), MOD_PACK_##D(d)}; MOD_CALL(ID, RET); }
#define MOD_BIND5(ID, NAME, RET, A, B, C, D, E) \
  static MOD_RESULT_##RET mod_##NAME(MOD_OUT_##RET MOD_ARG_TYPE_##A a, MOD_ARG_TYPE_##B b, MOD_ARG_TYPE_##C c, MOD_ARG_TYPE_##D d, MOD_ARG_TYPE_##E e) { \
    unsigned long mod_args[6] = {MOD_PACK_##A(a), MOD_PACK_##B(b), MOD_PACK_##C(c), MOD_PACK_##D(d), MOD_PACK_##E(e)}; MOD_CALL(ID, RET); }
#include "modengine_api.def"
#undef MOD_BIND0
#undef MOD_BIND1
#undef MOD_BIND2
#undef MOD_BIND3
#undef MOD_BIND4
#undef MOD_BIND5

#endif
