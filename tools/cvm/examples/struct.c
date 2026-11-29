extern void modprint(const char *format, ...);

struct Point {
  int x;
  int y;
};

int main(void) {
  struct Point position = {10, 20};
  position.x = position.x + 5;
  modprint("position: %d, %d\n", position.x, position.y);
  return 0;
}
