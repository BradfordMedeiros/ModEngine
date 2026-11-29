extern void modprint(const char *format, ...);

struct Point {
  int x;
  int y;
};

int sum(const struct Point *point) {
  return point->x + point->y;
}

int main(void) {
  struct Point positions[] = {{2, 4}, {10, 20}};
  struct Point *point = &positions[1];
  point->x += 5;
  modprint("position: %d, %d (sum: %d)\n", point->x, point->y, sum(point));
  return 0;
}
