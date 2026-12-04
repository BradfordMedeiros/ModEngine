int vm_benchmark_floating(unsigned int iterations) {
  float sum = 0.0f;
  for (unsigned int i = 0; i < iterations; ++i) {
    float x = (float)(i & 127u) * 0.125f;
    float y = (float)((i * 7u) & 63u) * 0.0625f;
    sum += x * y;
    if ((i & 63u) == 63u) {
      sum *= 0.5f;
    }
  }
  return (int)(sum * 16.0f);
}
