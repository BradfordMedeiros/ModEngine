float shadowDepthOcclusion(ivec2 texel, ivec2 size, float referenceDepth){
  if (any(lessThan(texel, ivec2(0))) || any(greaterThanEqual(texel, size))){
    return 0.0;
  }
  return referenceDepth > texelFetch(lightDepthTexture, texel, 0).r ? 1.0 : 0.0;
}

float filteredShadowOcclusion(vec2 uv, float referenceDepth){
  ivec2 size = ivec2(round(vec2(1.0) / shadowTexelSize));
  vec2 texelPosition = uv * vec2(size) - 0.5;
  ivec2 base = ivec2(floor(texelPosition));
  vec2 fraction = fract(texelPosition);
  float lower = mix(shadowDepthOcclusion(base, size, referenceDepth),
                    shadowDepthOcclusion(base + ivec2(1, 0), size, referenceDepth), fraction.x);
  float upper = mix(shadowDepthOcclusion(base + ivec2(0, 1), size, referenceDepth),
                    shadowDepthOcclusion(base + ivec2(1, 1), size, referenceDepth), fraction.x);
  return mix(lower, upper, fraction.y);
}

float shadowVisibility(vec3 normal, out float occlusion){
  occlusion = 0.0;
  if (!enableShadows || shadowLightIndex < 0 || shadowLightIndex >= getNumLights()){
    return 1.0;
  }

  float safeW = abs(sshadowCoord.w) > 0.000001 ? sshadowCoord.w : 0.000001;
  vec3 coord = (sshadowCoord.xyz / safeW) * 0.5 + 0.5;
  vec3 dx = dFdx(coord);
  vec3 dy = dFdy(coord);
  float determinant = dx.x * dy.y - dx.y * dy.x;
  float derivativeScale = length(dx.xy) * length(dy.xy);
  vec2 depthGradient = vec2(0.0);
  if (abs(determinant) > max(0.000000000001, derivativeScale * 0.00001)){
    depthGradient = vec2(dx.z * dy.y - dy.z * dx.y, dy.z * dx.x - dx.z * dy.x) / determinant;
  }

  if (sshadowCoord.w <= 0.0){
    return 1.0;
  }
  if (any(lessThan(coord, vec3(0.0))) || any(greaterThan(coord, vec3(1.0)))){
    return 1.0;
  }

  vec3 lightDir = lightsisdir[shadowLightIndex] ? normalize(lightsdir[shadowLightIndex])
    : normalize(lights[shadowLightIndex] - FragPos);
  float bias = max(0.00025 * (1.0 - max(dot(normal, lightDir), 0.0)), 0.00002);
  bias += min(dot(abs(depthGradient), shadowTexelSize * 0.5), 0.01);
  if (softShadows){
    int radius = clamp(shadowFilterRadius, 1, 4);
    for (int x = -radius; x <= radius; ++x){
      for (int y = -radius; y <= radius; ++y){
        vec2 offset = vec2(x, y) * shadowTexelSize;
        vec2 uv = coord.xy + offset;
        if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))){
          float sampleDepth = coord.z + clamp(dot(depthGradient, offset), -0.01, 0.01);
          occlusion += filteredShadowOcclusion(uv, sampleDepth - bias);
        }
      }
    }
    float width = float(2 * radius + 1);
    occlusion /= width * width;
  }else{
    occlusion = coord.z - bias > texture(lightDepthTexture, coord.xy).r ? 1.0 : 0.0;
  }
  return mix(1.0, clamp(shadowIntensity, -1.0, 2.0), occlusion);
}
