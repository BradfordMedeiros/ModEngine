#include "./object_util.h"

extern CustomApiBindings* mainApi;
extern World world;
extern engineState state;

void setGameObjectTexture(objid id, std::string texture){
  mainApi -> setSingleGameObjectAttr(id, "texture", texture);
}
std::string getGameObjectCustomTexture(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "custom-texture"));
  return value.has_value() ? *(value.value()) : "";
}
void setGameObjectCustomTexture(objid id, std::string texture){
  mainApi -> setSingleGameObjectAttr(id, "custom-texture", texture);
}
std::string getGameObjectOpacityTexture(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "opacity-texture"));
  return value.has_value() ? *(value.value()) : "";
}
void setGameObjectOpacityTexture(objid id, std::string texture){
  mainApi -> setSingleGameObjectAttr(id, "opacity-texture", texture);
}
void setGameObjectCubemap(objid id, std::string cubemap){
  mainApi -> setSingleGameObjectAttr(id, "cubemap", cubemap);
}
std::string getGameObjectCubemap(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "cubemap"));
  return value.has_value() ? *(value.value()) : "";
}
void setGameObjectCubemapReflection(objid id, glm::vec3 reflection){
  mainApi -> setSingleGameObjectAttr(id, "cubemap-reflection", reflection);
}
glm::vec3 getGameObjectCubemapReflection(objid id){
  std::optional<glm::vec3*> value = getTypeFromAttr<glm::vec3>(getObjectAttributePtr(world, id, "cubemap-reflection"));
  return value.has_value() ? *(value.value()) : glm::vec3(0.f, 5.f, 0.2f);
}
void setGameObjectTextureOffset(objid id, glm::vec2 offset){
  mainApi -> setSingleGameObjectAttr(id, "textureoffset", offset);
}
glm::vec2 getGameObjectTextureOffset(objid id){
  std::optional<glm::vec2*> value = getTypeFromAttr<glm::vec2>(getObjectAttributePtr(world, id, "textureoffset"));
  if (value.has_value()){
    return *(value.value());
  }
  return glm::vec2(0.f, 0.f);
}
void setGameObjectTextureSize(objid id, glm::vec2 offset){
  mainApi -> setSingleGameObjectAttr(id, "texturesize", offset);
}
glm::vec2 getGameObjectTextureSize(objid id){
  std::optional<glm::vec2*> value = getTypeFromAttr<glm::vec2>(getObjectAttributePtr(world, id, "texturesize"));
  if (value.has_value()){
    return *(value.value());
  }
  return glm::vec2(0.f, 0.f);
}

glm::vec2 getGameObjectTextureTiling(objid id){
  std::optional<glm::vec2*> value = getTypeFromAttr<glm::vec2>(getObjectAttributePtr(world, id, "texturetiling"));
  if (value.has_value()){
    return *(value.value());
  }
  return glm::vec2(0.f, 0.f);
}
void setGameObjectTextureTiling(objid id, glm::vec2 tiling){
  mainApi -> setSingleGameObjectAttr(id, "texturetiling", tiling);
}


void setGameObjectFriction(objid id, float friction){
  mainApi -> setSingleGameObjectAttr(id, "physics_friction", friction);
}
void setGameObjectGravity(objid id, glm::vec3 gravity){
  mainApi -> setSingleGameObjectAttr(id, "physics_gravity", gravity);
}

glm::vec3 getGameObjectVelocity(objid id){
  return mainApi -> getPhysicsVelocity(id);
}
void setGameObjectVelocity(objid id, glm::vec3 velocity){
  mainApi -> setPhysicsVelocity(id, velocity);
}

void setGameObjectTint(objid id, glm::vec4 tint){
  mainApi -> setSingleGameObjectAttr(id, "tint", tint);
}
glm::vec4 getGameObjectTint(objid id){
  std::optional<glm::vec4*> value = getTypeFromAttr<glm::vec4>(getObjectAttributePtr(world, id, "tint"));
  if (value.has_value()){
    return *(value.value());
  }
  modassert(false, "getGameObjectTint no tint");
  return glm::vec4(1.f, 1.f, 1.f, 1.f);
}

void setGameObjectStateEnabled(objid id, bool enable){
  mainApi -> setSingleGameObjectAttr(id, "state", enable ? std::string("enabled") : std::string("disabled"));
}
void setGameObjectMeshEnabled(objid id, bool enable){
  mainApi -> setSingleGameObjectAttr(id, "disabled", enable ? "false" : "true");
}


bool isGameObjectPhysicsDynamic(objid id){
  std::optional<bool*> value = getTypeFromAttr<bool>(getObjectAttributePtr(world, id, "physics_type"));
  if (value.has_value()){
    auto isStatic = *(value.value());
    return !isStatic;
  }
  modassert(false, "no physics isGameObjectPhysicsDynamic - unexpected");
  return false; 
}
void setGameObjectPhysicsDynamic(objid id, bool isDynamic){
   mainApi -> setSingleGameObjectAttr(id, "physics_type", isDynamic ? "dynamic" : "static");
}

bool isGameObjectPhysicsEnabled(objid id){
  std::optional<bool*> value = getTypeFromAttr<bool>(getObjectAttributePtr(world, id, "physics"));
  if (value.has_value()){
   return *(value.value());
  }
  modassert(false, "no physics enabled - unexpected");
  return false; 
}
void setGameObjectPhysicsEnable(objid id, bool enable){
  mainApi -> setSingleGameObjectAttr(id, "physics", enable ? "enabled" : "disabled");
}


void setGameObjectPhysicsMass(objid id, float mass){
  mainApi -> setGameObjectAttr(
    id, 
    {
      GameobjAttribute { .field = "physics_mass", .attributeValue = mass },
    }
  ); 
}

void setGameObjectPhysics(objid id, float mass, float restitution, float friction, glm::vec3 gravity){
  mainApi -> setGameObjectAttr(
    id, 
    {
      GameobjAttribute { .field = "physics_mass", .attributeValue = mass },
      GameobjAttribute { .field = "physics_restitution", .attributeValue = restitution },
      GameobjAttribute { .field = "physics_friction", .attributeValue = friction },
      GameobjAttribute { .field = "physics_gravity", .attributeValue = gravity },
    }
  );
}
void setGameObjectPhysicsOptions(objid id, glm::vec3 angle, glm::vec3 linear, glm::vec3 gravity){
  mainApi -> setGameObjectAttr(
    id, 
    {
      GameobjAttribute { .field = "physics_angle", .attributeValue = angle },
      GameobjAttribute { .field = "physics_linear", .attributeValue = linear },
      GameobjAttribute { .field = "physics_gravity", .attributeValue = gravity },
    }
  );
}

void setGameObjectEmission(objid id, std::optional<glm::vec3> emission){
  mainApi -> setGameObjectAttr(
    id,
    {
       GameobjAttribute { .field = "emission", .attributeValue = emission.has_value() ? emission.value() : glm::vec3(0.f, 0.f, 0.f) },
    }
  );
}

void setGameObjectEmitterEffectTint(objid id, glm::vec4 tint){
  mainApi -> setSingleGameObjectAttr(id, "effect-tint", tint);
}

std::string getGameObjectLayer(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "layer"));
  modassert(value.has_value(), "no layer");
  return *(value.value());
}
void setGameObjectLayer(objid id, std::string layer){
  mainApi -> setSingleGameObjectAttr(id, "layer", layer);
}

std::string getGameObjectShader(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "shader"));
  modassert(value.has_value(), "no shader");
  return *(value.value());
}

void setGameObjectShader(objid id, std::string shader){
  mainApi -> setSingleGameObjectAttr(id, "shader", shader);
}

bool getGameObjectHasCollision(objid id){
  std::optional<bool*> value = getTypeFromAttr<bool>(getObjectAttributePtr(world, id, "physics_collision"));
  modassert(value.has_value(), "no shader");
  return *(value.value());
}

void setGameObjectHasCollision(objid id, bool hasCollision){
  mainApi -> setSingleGameObjectAttr(id, "physics_collision", hasCollision);
}

std::string getGameObjectPhysicsShape(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "physics_shape"));
  modassert(value.has_value(), "no shader");
  return *(value.value());
}

void setGameObjectPhysicsShape(objid id, std::string shape){
  mainApi -> setSingleGameObjectAttr(id, "physics_shape", shape);
}


LightType getGameObjectLightType(objid id){
  return world.objectMapping.light.at(id).type;
}
void setGameObjectLightType(objid id, LightType type){
  world.objectMapping.light.at(id).type = type;
}

glm::vec3 getGameObjectLightAttenutation(objid id){
  return world.objectMapping.light.at(id).attenuation;
}
void setGameObjectLightAttenutation(objid id, glm::vec3 value){
  world.objectMapping.light.at(id).attenuation = value;
}

glm::vec3 getGameObjectLightColor(objid id){
  return world.objectMapping.light.at(id).color;
}
void setGameObjectLightColor(objid id, glm::vec3 value){
  world.objectMapping.light.at(id).color = value;
}

std::string getGameObjectText(objid id){
  return world.objectMapping.text.at(id).value;
}
void setGameObjectText(objid id, std::string text){
  world.objectMapping.text.at(id).value = text;
}
glm::vec4 getGameObjectTextTint(objid id){
  return world.objectMapping.text.at(id).tint;
}
void setGameObjectTextTint(objid id, glm::vec4 tint){
  world.objectMapping.text.at(id).tint = tint;
}
TextWrap getGameObjectTextWrap(objid id){
  return world.objectMapping.text.at(id).wrap;
}
void setGameObjectTextWrap(objid id, TextWrap textWrap){
  world.objectMapping.text.at(id).wrap = textWrap;
}

bool isGameObjectAutoplay(objid id){
  std::optional<std::string*> value = getTypeFromAttr<std::string>(getObjectAttributePtr(world, id, "autoplay"));
  if (!value.has_value()){
    return false;
  }
  return *value.value() == "true";
}
void setGameObjectAutoplay(objid id, bool autoplay){
    mainApi -> setSingleGameObjectAttr(id, "autoplay", autoplay ? "true" : "false");
}
bool isGameObjectLoop(objid id){
  std::optional<bool*> value = getTypeFromAttr<bool>(getObjectAttributePtr(world, id, "loop"));
  if (!value.has_value()){
    return false;
  }
  return *value.value();
}
void setGameObjectLoop(objid id, bool loop){
  mainApi -> setSingleGameObjectAttr(id, "loop", loop);

}
bool isGameObjectCenter(objid id){
  return world.objectMapping.sound.at(id).center;
}
void setGameObjectCenter(objid id, bool center){
  world.objectMapping.sound.at(id).center = center;
}
float getGameObjectSoundVolume(objid id){
  return world.objectMapping.sound.at(id).volume;
}
void setGameObjectSoundVolume(objid id, float volume){
  mainApi -> setSingleGameObjectAttr(id, "volume", volume);
}
std::string getGameObjectSoundClip(objid id){
  return world.objectMapping.sound.at(id).clip;
}
void setGameObjectSoundClip(objid id, std::string clip){
   mainApi -> setSingleGameObjectAttr(id, "clip", clip);
}

std::string getEmitterEffect(objid id){
  return world.objectMapping.emitter.at(id).effekseer;
}
void setEmitterEffect(objid id, std::string particle){
   mainApi -> setSingleGameObjectAttr(id, "effekseer", particle);
}
std::optional<glm::vec4> getEmitterEffectTint(objid id){
  return world.objectMapping.emitter.at(id).tint;
}
void setEmitterEffectTint(objid id, glm::vec4 tint){
  mainApi -> setSingleGameObjectAttr(id, "effect-tint", tint);
}

glm::vec3* getColorGrade(){
  return &state.colorGrade;
}

float* getSaturation(){
  return &state.saturation;
}

float* getContrast(){
  return &state.contrast;
}

glm::vec2* getChromatic(){
  return &state.chromatic;
}

float* getDigitalAmount(){
  return &state.digitalAmount;
}

ObjectType getObjectType(objid id){
  auto name = mainApi -> getGameObjNameForId(id).value();
  auto type = getObjectType(name);  
  return type;
}


bool isEditorDebug(){
  return state.showDebug;
}
void setEditorDebug(bool show){
  state.showDebug = show;
}
bool isShowCamera(){
  return (state.showDebugMask & 0b10) != 0;
}
void setShowCamera(bool show){
  if (show){
    state.showDebugMask = state.showDebugMask | 0b10;
  }else{
    state.showDebugMask = state.showDebugMask & ~(0b10);
  }
}
bool isShowLights(){
  return (state.showDebugMask & 0b1000) != 0;
}
void setShowLights(bool show){
  if (show){
    state.showDebugMask = state.showDebugMask | 0b1000;
  }else{
    state.showDebugMask = state.showDebugMask & ~(0b1000);
  }
}
bool isShowEmitters(){
  return (state.showDebugMask & 0b100000) != 0;
}
void setShowEmitters(bool show){
  if (show){
    state.showDebugMask = state.showDebugMask | 0b100000;
  }else{
    state.showDebugMask = state.showDebugMask & ~(0b100000);
  }
}
bool isShowSound(){
  return (state.showDebugMask & 0b100) != 0;
}
void setShowSound(bool show){
  if (show){
    state.showDebugMask = state.showDebugMask | 0b100;
  }else{
    state.showDebugMask = state.showDebugMask & ~(0b100);
  }
}


std::optional<objid> activeSceneId(){
  auto selected = mainApi -> selected();
  if (selected.size() == 0){
    return std::nullopt;
  }
  auto selectedId = selected.at(0);
  auto sceneId = mainApi -> listSceneId(selectedId);
  return sceneId;
}

bool isMuted(){
  return state.muteSound;
}
void setIsMuted(bool isMuted){
  state.muteSound = isMuted;
}

bool isDiffuseEnabled(){
  return state.enableDiffuse;
}
void setDiffuseEnabled(bool enabled){
  state.enableDiffuse = enabled;
}
bool isSpecularEnabled(){
  return state.enableSpecular;
}
void setSpecularEnabled(bool enabled){
  state.enableSpecular = enabled;
}
bool isBloomEnabled(){
  return state.enableBloom;
}
void setBloomEnabled(bool enabled){
  state.enableBloom = enabled;
}
bool isSsaoEnabled(){
  return state.enableSsao;
}
void setSsaoEnabled(bool enabled){
  state.enableSsao = enabled;
}
float ssaoIntensity(){
  return state.ssaoIntensity;
}
void setSsaoIntensity(float value){
  state.ssaoIntensity = value;
}
bool isAttenuationEnabled(){
  return state.enableAttenuation;
}
void setAttenuationEnabled(bool enabled){
  state.enableAttenuation = enabled;
}
bool isShadowsEnabled(){
  return state.enableShadows;
}
void setShadowsEnabled(bool enabled){
  state.enableShadows = enabled;
}
float shadowIntensity(){
  return state.shadowIntensity;
}
void setShadowIntensity(float value){
  state.shadowIntensity = value;
}
bool isSoftShadowsEnabled(){
  return state.softShadows;
}
void setSoftShadowsEnabled(bool enabled){
  state.softShadows = enabled;
}
int shadowFilterRadius(){
  return state.shadowFilterRadius;
}
void setShadowFilterRadius(int radius){
  state.shadowFilterRadius = radius;
}
bool isShadowTintEnabled(){
  return state.shadowTintEnabled;
}
void setShadowTintEnabled(bool enabled){
  state.shadowTintEnabled = enabled;
}
glm::vec3 shadowTint(){
  return state.shadowTint;
}
void setShadowTint(glm::vec3 value){
  state.shadowTint = value;
}
bool isExposureEnabled(){
  return state.enableExposure;
}
void setExposureEnabled(bool enabled){
  state.enableExposure = enabled;
}
bool isGammaEnabled(){
  return state.enableGammaCorrection;
}
void setGammaEnabled(bool enabled){
  state.enableGammaCorrection = enabled;
}
bool isSkyboxEnabled(){
  return state.showSkybox;
}
void setSkyboxEnabled(bool enabled){
  state.showSkybox = enabled;
}
glm::vec3 skyboxColor(){
  return state.skyboxcolor;
}
void setSkyboxColor(glm::vec3 color){
  state.skyboxcolor = color;
}
bool isCullEnabled(){
  return state.cullEnabled;
}
void setCulling(bool cullEnabled);
void setCullEnabled(bool enabled){
  state.cullEnabled = enabled;
  setCulling(state.cullEnabled);
}
bool isFogEnabled(){
  return state.enableFog;
}
void setFogEnabled(bool enabled){
  state.enableFog = enabled;
}
float fogMinCutoff(){
  return state.fogMinCutoff;
}
void setFogMinCutoff(float value){
  state.fogMinCutoff = value;
}
float fogMaxCutoff(){
  return state.fogMaxCutoff;
}
void setFogMaxCutoff(float value){
  state.fogMaxCutoff = value;
}
glm::vec4 fogColor(){
  return state.fogColor;
}
void setFogColor(glm::vec4 value){
  state.fogColor = value;
}

glm::vec3 ambientLight(){
  return state.ambient;
}
void setAmbientLightColor(glm::vec3 amount){
  state.ambient = amount;
}

void setManipulatorMode(ManipulatorMode mode){
  state.manipulatorMode = mode;
}
ManipulatorMode getManipulatorMode(){
  return state.manipulatorMode;
}
bool isTranslateMirror(){
  return state.translateMirror;
}
void setTranslateMirror(bool isEnabled){
  state.translateMirror = isEnabled;
}
bool isUniformScale(){
  return state.preserveRelativeScale;
}
void setUniformScale(bool isEnabled){
  state.preserveRelativeScale = isEnabled;
}

Axis getManipulatorAxis(){
  return state.manipulatorAxis;
}
void setManipulatorAxis(Axis axis){
  state.manipulatorAxis = axis;
}

bool isGroupSelection(){
  return state.groupSelection;
}
void setGroupSelection(bool groupSelection){
  state.groupSelection = groupSelection;
}

SNAPPING_MODE getModeRotate(){
  return state.rotateMode;
}
void setModeRotate(SNAPPING_MODE mode){
  state.rotateMode = mode;
}
SNAPPING_MODE getModeTranslate(){
  return state.manipulatorPositionMode;
}
void setModeTranslate(SNAPPING_MODE mode){
  state.manipulatorPositionMode = mode;
}

std::vector<TextureInfo> getTextures(){
  std::vector<TextureInfo> textures;

  // This is based off loaded textures which is wrong
  for (auto& [textureName, texture] : world.textures){
    textures.push_back(TextureInfo {
      .name = textureName.c_str(),
      .textureId = texture.texture.textureId,
    });
  }
  return textures;
}


void setVisualizeVoxelLighting(bool enabled){
  state.visualizeVoxelLightingCells = enabled;
}
bool isVisualizeVoxelLighting(){
  return state.visualizeVoxelLightingCells;
}