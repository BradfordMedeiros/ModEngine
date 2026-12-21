#version 330 core

in vec2 TexCoords;
out float FragColor;

uniform sampler2D depthTexture;
uniform mat4 projection;
uniform mat4 inverseProjection;

float readDepth(vec2 uv){
    ivec2 size = textureSize(depthTexture, 0);
    return texelFetch(depthTexture, clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1), 0).r;
}

vec3 viewPosition(vec2 uv, float depth){
    vec4 position = inverseProjection * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return position.xyz / position.w;
}

void main(){
    float depth = readDepth(TexCoords);
    if (depth >= 0.999999){
        FragColor = 1.0;
        return;
    }

    vec2 texel = 1.0 / vec2(textureSize(depthTexture, 0));
    vec3 position = viewPosition(TexCoords, depth);
    vec3 left = viewPosition(TexCoords - vec2(texel.x, 0.0), readDepth(TexCoords - vec2(texel.x, 0.0))) - position;
    vec3 right = viewPosition(TexCoords + vec2(texel.x, 0.0), readDepth(TexCoords + vec2(texel.x, 0.0))) - position;
    vec3 down = viewPosition(TexCoords - vec2(0.0, texel.y), readDepth(TexCoords - vec2(0.0, texel.y))) - position;
    vec3 up = viewPosition(TexCoords + vec2(0.0, texel.y), readDepth(TexCoords + vec2(0.0, texel.y))) - position;
    vec3 dx = dot(left, left) < dot(right, right) ? -left : right;
    vec3 dy = dot(down, down) < dot(up, up) ? -down : up;
    vec3 crossNormal = cross(dx, dy);
    if (dot(crossNormal, crossNormal) < 1e-12){
        FragColor = 1.0;
        return;
    }
    vec3 normal = normalize(crossNormal);
    if (dot(normal, -position) < 0.0) normal = -normal;

    float angle = 6.2831853 * fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453);
    vec3 reference = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
    vec3 tangent = normalize(cross(reference, normal));
    vec3 bitangent = cross(normal, tangent);
    float occlusion = 0.0;
    const float radius = 0.8;
    for (int i = 0; i < 16; ++i){
        float fraction = (float(i) + 0.5) / 16.0;
        float azimuth = angle + float(i) * 2.399963;
        float elevation = mix(0.15, 0.95, fract(float(i) * 0.618034));
        vec3 direction = tangent * cos(azimuth) * sqrt(1.0 - elevation * elevation)
                       + bitangent * sin(azimuth) * sqrt(1.0 - elevation * elevation)
                       + normal * elevation;
        vec3 samplePosition = position + direction * radius * mix(0.15, 1.0, fraction * fraction);
        vec4 projected = projection * vec4(samplePosition, 1.0);
        if (projected.w <= 0.0) continue;
        vec2 sampleUv = projected.xy / projected.w * 0.5 + 0.5;
        if (any(lessThan(sampleUv, vec2(0.0))) || any(greaterThanEqual(sampleUv, vec2(1.0)))) continue;
        float sampleDepth = readDepth(sampleUv);
        if (sampleDepth >= 0.999999) continue;
        float sampleZ = viewPosition(sampleUv, sampleDepth).z;
        float rangeWeight = smoothstep(0.0, 1.0, radius / max(abs(position.z - sampleZ), 0.0001));
        occlusion += (sampleZ >= samplePosition.z + 0.025 ? 1.0 : 0.0) * rangeWeight;
    }
    FragColor = 1.0 - 0.8 * occlusion / 16.0;
}
