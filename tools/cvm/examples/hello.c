extern void modprint(const char *format, ...);

#include <modengine.h>

struct TestType {
   int someValue;

};


int main(void) {
  int count = 42;
  modprint("slopc:  Hello from C! Count: %d\n", count);

  struct TestType testType;
  testType.someValue = 102;

  modprint("slopc some value is %d", testType.someValue);

  while(1){
    modprint("this is slop\n");
    mod_yield();
  }

  return 0;
}
