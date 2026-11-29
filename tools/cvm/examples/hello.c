extern void modprint(const char *format, ...);


struct TestType {
   int someValue;

};


int main(void) {
  int count = 42;
  modprint("slopc:  Hello from C! Count: %d\n", count);

  struct TestType testType;
  testType.someValue = 102;

  modprint("slopc some value is %d", testType.someValue);

  for (int i = 0 ; i < 10; i++){
    modprint("slopc: i is %d\n", i);
  }

  return 0;
}
