int vm_benchmark_branches(unsigned int iterations) {
  unsigned int state = 0x12345678u;
  unsigned int total = 0;
  for (unsigned int i = 0; i < iterations; ++i) {
    state = state * 1664525u + 1013904223u;
    switch (state >> 29) {
    case 0: total += state; break;
    case 1: total ^= state >> 4; break;
    case 2: total -= state | 1u; break;
    case 3: total += state ^ i; break;
    case 4: total ^= state << 3; break;
    case 5: total += state >> 8; break;
    case 6: total -= state ^ (i << 2); break;
    default: total ^= state + i; break;
    }
  }
  return (int)(total & 0x7fffffffu);
}
