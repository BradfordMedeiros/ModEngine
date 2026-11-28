float shadowVisibility(vec3 normal){
  if (!enableShadows || shadowLightIndex < 0 || shadowLightIndex >= getNumLights() || sshadowCoord.w <= 0.0){
    return 1.0;
  }

  vec3 coord = (sshadowCoord.xyz / sshadowCoord.w) * 0.5 + 0.5;
  if (any(lessThan(coord, vec3(0.0))) || any(greaterThan(coord, vec3(1.0)))){
    return 1.0;
  }

  vec3 lightDir = lightsisdir[shadowLightIndex] ? normalize(lightsdir[shadowLightIndex])
    : normalize(lights[shadowLightIndex] - FragPos);
  float bias = max(0.00025 * (1.0 - max(dot(normal, lightDir), 0.0)), 0.00002);
  float occlusion = 0.0;
  for (int x = -1; x <= 1; ++x){
    for (int y = -1; y <= 1; ++y){
      vec2 uv = coord.xy + vec2(x, y) * shadowTexelSize;
      if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))){
        occlusion += coord.z - bias > texture(lightDepthTexture, uv).r ? 1.0 : 0.0;
      }
    }
  }
  return mix(1.0, clamp(shadowIntensity, 0.0, 1.0), occlusion / 9.0);
}
