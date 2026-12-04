#include <modengine.h>
#include "overlay.c"

int main(void) {
  for (;;) {
    draw_debug_overlay();
    mod_yield();
  }
}
