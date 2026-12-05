#version 430 

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;
in mat3 TangentToWorld;
in vec4 sshadowCoord;
in vec3 ambientVoxelColor;
in vec3 vertColor;

flat in int instanceId;

layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BloomColor;
layout (location = 2) out vec4 EncodeId;
layout (location = 3) out vec4 UVCoords;


// per object
uniform sampler2D maintexture;
uniform sampler2D emissionTexture;
uniform sampler2D opacityTexture;  // todo remove this and make this a special shader to accomplish this instead

uniform sampler2D lightDepthTexture;
uniform samplerCube cubemapTexture;
uniform sampler2D roughnessTexture;
uniform sampler2D normalTexture;
uniform sampler2D lightTexture;
uniform vec4 tint;
uniform vec3 cubemapReflection;

uniform bool hasDiffuseTexture;
uniform bool hasEmissionTexture;
uniform bool hasOpacityTexture;
uniform bool hasCubemapTexture;
uniform bool hasRoughnessTexture;
uniform bool hasNormalTexture;
uniform bool sky;

uniform vec2 textureOffset;
uniform vec2 textureTiling;
uniform vec2 textureSize;
uniform float discardTexAmount;  // this is rare and should just be done as a special shader if i need this

uniform vec4 encodedid;
uniform int textureid;
uniform float time;


// per frame
uniform vec3 cameraPosition;
uniform int numlights;
uniform vec3 lights[ $LIGHT_BUFFER_SIZE ];
uniform vec3 lightscolor[ $LIGHT_BUFFER_SIZE ];
uniform vec3 lightsdir[ $LIGHT_BUFFER_SIZE ];
uniform mat4 lightsdirmat[ $LIGHT_BUFFER_SIZE ];
uniform vec3 lightsatten[ $LIGHT_BUFFER_SIZE ];
uniform float lightsmaxangle[ $LIGHT_BUFFER_SIZE ];
uniform float lightsangledelta[ $LIGHT_BUFFER_SIZE ];
uniform bool lightsisdir[ $LIGHT_BUFFER_SIZE ];
uniform vec4 lightstexindex[ $LIGHT_BUFFER_SIZE ];



// globalish settings
uniform bool enableLighting;
uniform bool enableAttenutation;
uniform bool enableShadows;
uniform bool enableDiffuse;
uniform bool enableSpecular;
uniform bool visualizeVoxelLighting;

uniform float shadowIntensity;
uniform bool softShadows;
uniform int shadowFilterRadius;
uniform vec3 shadowTint;
uniform bool shadowTintEnabled;
uniform int shadowLightIndex;
uniform vec2 shadowTexelSize;

uniform vec3 ambientAmount;
uniform vec3 emissionAmount;
uniform float bloomThreshold;

uniform bool useInstancing;
uniform vec4 instanceColors[4];


// numCellsDim ^ 3 = voxelLightSize
// https://stackoverflow.com/questions/20647207/glsl-replace-large-uniform-int-array-with-buffer-or-texture
// todo make lighting info here a ubo

int numCellsDim = $NUM_CELLS_DIM;
uniform int voxelcellwidth;
uniform bool enableVoxelLighting;
uniform vec3 voxelOffset;
uniform int defaultVoxelLight;

layout(std430, binding = 0) buffer LargeBlock {
  int voxelindexs2[];  // vec4 alignment....could pack better probably then
};

float convertBase(float value, float fromBaseLow, float fromBaseHigh, float toBaseLow, float toBaseHigh){
  return ((value - fromBaseLow) * ((toBaseHigh - toBaseLow) / (fromBaseHigh - fromBaseLow))) + toBaseLow;
}
int xyzToIndex(int x, int y, int z){
  return x + (numCellsDim * y) + (numCellsDim * numCellsDim * z);
}

ivec3 calcLightIndexValues(out bool outOfRange, out vec3 _indexFloat){
  outOfRange = false;

  vec3 voxelSamplingPosition = FragPos + voxelOffset + (normalize(Normal) * 0.0001);  // this bias is so things aligned to the edge sample the interior they are facing.
  float newValueXFloat = convertBase(voxelSamplingPosition.x, voxelcellwidth * numCellsDim * -0.5, voxelcellwidth * numCellsDim * 0.5, 0, numCellsDim);
  int newValueX = int(newValueXFloat);
  if (newValueXFloat >= numCellsDim || newValueXFloat < 0){
    outOfRange = true;
  }

  float newValueYFloat = convertBase(voxelSamplingPosition.y, voxelcellwidth * numCellsDim * -0.5, voxelcellwidth * numCellsDim * 0.5, 0, numCellsDim);
  int newValueY = int(newValueYFloat);
  if (newValueYFloat >= numCellsDim || newValueYFloat < 0){
    outOfRange = true;
  }

  float newValueZFloat = convertBase(voxelSamplingPosition.z, voxelcellwidth * numCellsDim * -0.5, voxelcellwidth * numCellsDim * 0.5, 0, numCellsDim);
  int newValueZ = int(newValueZFloat);
  if (newValueZFloat >= numCellsDim || newValueZFloat < 0){
    outOfRange = true; 
  }
  if (outOfRange){  // maybe i should clamp this instead? 
    return ivec3(0, 0, 0);
  }

  _indexFloat = vec3(newValueXFloat, newValueYFloat, newValueZFloat);
  return ivec3(newValueX, newValueY, newValueZ);
}

int calcLightIndex(){
  bool outOfRange = false;
  vec3 floatValues = vec3(0.f, 0.f, 0.f);
  ivec3 indexs = calcLightIndexValues(outOfRange, floatValues);
  if (outOfRange){  // maybe i should clamp this instead? 
    return -1;
  }
  int finalIndex2 = xyzToIndex(indexs.x, indexs.y, indexs.z);
  int lightIndex = voxelindexs2[finalIndex2];
  return lightIndex;
}

void getLights(out int lights[ $LIGHTS_PER_VOXEL ]){
  lights[0] = calcLightIndex();
  for (int i = 1; i < $LIGHTS_PER_VOXEL ; i++){
    lights[i] = -1;  // -1 => no light
  }
}

vec3 lookupAmbientLight(){
  return ambientAmount + vertColor;
}

int getNumLights(){
  return min(numlights, $LIGHT_BUFFER_SIZE );
}

float calcAttenutation(int lightNumber){
  vec3 lightPos = lights[lightNumber];
  float distanceToLight = length(lightPos - FragPos);
  vec3 attenuationTerms = lightsatten[lightNumber];
  float constant = attenuationTerms.x;
  float linear = attenuationTerms.y;
  float quadratic = attenuationTerms.z;
  float attenuation = enableAttenutation ? (1.0 / (constant + (linear * distanceToLight) + (quadratic * (distanceToLight * distanceToLight)))) : 1;
  return attenuation;
}

#include "./res/shaders/default/algorithms/shadow.glsl"
#include "./res/shaders/default/algorithms/phong.glsl"

void mainAlgorithm(out vec4 _fragColor, out vec3 _normal, vec2 extraUvOffset, vec2 texCoord){
  EncodeId = vec4(encodedid.x, encodedid.y, encodedid.z, encodedid.w);
  UVCoords = vec4(TexCoord.x, TexCoord.y, textureid, 0);

    /////////
    vec2 NewTexCoord = texCoord;
    if (sky){
      vec3 toVertex = FragPos - cameraPosition;
      float dist = length(toVertex);        // distance from camera to vertex
      NewTexCoord = toVertex.xz / dist * 2.4; // divide by distance → perspective      
    }

    /////////////////

    if (sky && hasCubemapTexture){
      _fragColor = tint * texture(cubemapTexture, normalize(vec3(FragPos.x, FragPos.y, -1 * FragPos.z)));
      return;
    }

    vec2 offsetTexCoord = vec2(NewTexCoord.x, NewTexCoord.y); 
  
    vec2 adjustedTexCoord = mod(offsetTexCoord * textureTiling, 1) * textureSize + textureOffset;
    adjustedTexCoord = adjustedTexCoord + extraUvOffset;

    vec4 diffuseColor = hasDiffuseTexture ? texture(maintexture, adjustedTexCoord) : vec4(1, 1, 1, 1);
    vec4 emissionColor = texture(emissionTexture, adjustedTexCoord);

    vec4 texColor = diffuseColor;
    vec3 finalEmission = (hasEmissionTexture ? vec3(emissionAmount.r * emissionColor.r, emissionAmount.g * emissionColor.g, emissionAmount.b * emissionColor.b) : vec3(0, 0, 0));
    
    if (texColor.a < 0.1){
      discard;
    }

    vec3 normal = normalize(Normal);
    if (hasNormalTexture){
      vec3 normalTexColor = texture(normalTexture, adjustedTexCoord).rgb ;
      //normal = normalize(TangentToWorld * vec3(normalTexColor.r * 2 - 1, normalTexColor.g * 2 - 1, normalTexColor.b * 2 - 1));
      normal = normalize(transpose(TangentToWorld) * vec3(normalTexColor.r * 2 - 1, normalTexColor.g * 2 - 1, normalTexColor.b * 2 - 1));
    }

    _normal = normal;

    /*if (hasNormalTexture){
      vec3 normalTexColor = texture(normalTexture, adjustedTexCoord).rgb ;
      normal = normalize(vec3(normalTexColor.r * 2 - 1, normalTexColor.g * 2 - 1, normalTexColor.b * 2 - 1));
    }*/
//    texColor = texture(normalTexture, adjustedTexCoord).rgba;
    
  
    vec3 lightPosition = vec3(0, 0, 0);
    bool hasLight = false;

    mat4 lightRot = mat4(1.f);
    float shadowOcclusion;
    vec3 shadowLoss;
    vec4 color  =  vec4(calculatePhongLight(normal, lightPosition, hasLight, visualizeVoxelLighting, lightRot, shadowOcclusion, shadowLoss), 1.0) * texColor;

    vec4 lightTex = lightstexindex[0];
    if (hasLight && lightTex.x > -1){

      vec3 dir = normalize(FragPos - lightPosition) ;  // Light-to-fragment direction
      //dir = normalize(dir + normalize(lightRot));

      dir = (inverse(lightRot) * vec4(dir.xyz, 1.0)).xyz;


      float azimuth = atan(dir.z, dir.x);         // [-π, π]
      float elevation = acos(clamp(dir.y, -1.0, 1.0)); // [0, π]

      // Convert to [0,1] range
      float u = (azimuth + 3.1416) / (2.0 * 3.1416);
      float v = elevation / PI;
      // u goes between 0 an d 1


      vec2 baseUV = vec2((u * lightTex.z) + lightTex.x, (v * lightTex.w) + lightTex.y);  // These are your texture coordinates

      //vec2 baseUV = lightstexindex[0].xy;

      //vec2 baseUV = vec2(u, v);
      

      vec2 uv = baseUV; // + vec2(cos(time * 0.002), sin(time * 0.002));

      vec4 lightTextureColor = texture(lightTexture, uv);
  
      //color = color + vec4(lightTextureColor.rgb, 0);      
      color = color  + vec4(0.05 * lightTextureColor.r, 0.05 * lightTextureColor.g, 0.05 * lightTextureColor.b, 0);      

    }


    if (enableLighting){
      _fragColor = (tint *  vec4(color.xyz, color.w) + vec4(finalEmission.rgb, 0));
    }else{
      _fragColor = tint * texColor;
    }

    float baseContribution = 1.0;
    if (hasCubemapTexture && cubemapReflection.x > 0.0){
      vec3 viewDirection = normalize(FragPos - cameraPosition);
      vec3 reflectionDirection = reflect(viewDirection, normal);
      vec3 environmentDirection = vec3(reflectionDirection.x, reflectionDirection.y, -reflectionDirection.z);
      vec3 environmentColor = texture(cubemapTexture, environmentDirection).rgb;
      float fresnel = pow(1.0 - max(dot(normal, -viewDirection), 0.0), cubemapReflection.y);
      float reflectionAmount = cubemapReflection.x * mix(cubemapReflection.z, 1.0, fresnel);
      baseContribution = max(1.0 - reflectionAmount, 0.0);
      _fragColor.rgb = (_fragColor.rgb * baseContribution) + (environmentColor * reflectionAmount);
    }

    if (enableLighting && shadowTintEnabled){
      vec3 finalShadowLoss = shadowLoss * texColor.rgb * tint.rgb * baseContribution;
      if (max(max(finalShadowLoss.r, finalShadowLoss.g), finalShadowLoss.b) > 0.0001){
        _fragColor.rgb = mix(_fragColor.rgb, shadowTint, shadowOcclusion);
      }
    }

    //if (useInstancing && instanceId > 0){
    //  FragColor.a = 0.2;
    //}

    // TODO -> what would be a better thesholding function? 
    float brightness = _fragColor.r + _fragColor.g + _fragColor.b;
    if(brightness > bloomThreshold){
      BloomColor = vec4(_fragColor.rgb, 1.0);
    }else{
      BloomColor = vec4(0.0, 0.0, 0.0, 1.0);    
    }       

}