extern void engine_print_i32(int value);

int main(void) {
  int count = 0;
  while (count < 3) {
    engine_print_i32(count);
    count = count + 1;
  }
  return count;
}
