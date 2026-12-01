int vm_benchmark_workload(unsigned int iterations) {
  unsigned int state[64];
  unsigned int sum = 0;
  for (unsigned int i = 0; i < 64; ++i)
    state[i] = 0x9e3779b9u ^ (i * 0x85ebca6bu);
  for (unsigned int i = 0; i < iterations; ++i) {
    unsigned int index = (i * 17u) & 63u;
    unsigned int value = state[index];
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    state[index] = value + i;
    sum += state[index] ^ (i * 0x27d4eb2du);
  }
  return (int)(sum & 0x7fffffffu);
}
