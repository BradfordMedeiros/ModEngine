int vm_benchmark_memory(unsigned int iterations) {
  unsigned int values[2048];
  unsigned int state = 1234567u;
  unsigned int sum = 0;
  for (unsigned int i = 0; i < 2048; ++i) values[i] = i * 31u + 7u;
  for (unsigned int i = 0; i < iterations; ++i) {
    state = state * 1664525u + 1013904223u;
    unsigned int index = (state >> 8) & 2047u;
    unsigned int value = values[index];
    values[index] = value + state;
    sum ^= value + (i * 3u);
  }
  return (int)(sum & 0x7fffffffu);
}
