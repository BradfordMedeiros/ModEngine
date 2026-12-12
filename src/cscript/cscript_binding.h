#ifndef MOD_CSCRIPT_BINDING
#define MOD_CSCRIPT_BINDING

#include <string>
#include <functional>
#include <any>
#include <cstdint>
#include <memory>
#include <glm/gtx/compatibility.hpp>
#include "../common/util.h"
#include "../perf/profiling.h"
#include "../perf/benchstats.h"
#include "../scene/objtypes/lighting/scene_lighting.h"
#include "../scene/common/util/types.h"
#include "../scene/physics_common.h"
#include "../scene/scene_sandbox.h"
#include "../network/http.h"
#include "../mapcompile.h"
#include "../scene/objtypes/sound/sound.h"
#include "../scene/objtypes/sound/midi/types.h"

namespace modengine::cvm {
struct RiscvVm;
}

struct CustomApiBindings {
  int32_t (*listSceneId)(int32_t objid);
  int32_t (*loadScene)(std::string sceneFile, std::vector<std::vector<std::string>> additionalTokens, std::optional<std::string> name, std::optional<std::vector<std::string>> tags);
  void (*unloadScene)(int32_t id);
  void (*resetScene)(std::optional<objid> sceneId);
  std::vector<int32_t> (*listScenes)(std::optional<std::vector<std::string>> tags);
  std::vector<std::string> (*listSceneFiles)(std::optional<objid> sceneId);
  std::optional<objid> (*sceneIdByName)(std::string name);
  std::optional<std::string>(*sceneNameById)(objid id);
  std::set<objid>(*listObjAndDescInScene)(objid sceneId);
  std::set<objid> (*getChildrenIdsAndParent)(objid id);
  objid (*rootSceneId)();
  std::vector<ScenegraphDebug> (*scenegraph)();
  void (*createScene)(std::string scenename);
  void (*deleteScene)(std::string scenename);
  Transformation (*getCameraTransform)(int viewportIndex);
  void (*moveDefaultCameraAbs)(glm::vec3 position);
  void (*setDefaultCameraRotation)(glm::quat orientation);
  void (*moveCameraTo)(objid id, glm::vec3 pos, std::optional<float> duration);  // this should be deleted - move through normal methods instead
  std::vector<objid> (*idsInGroupById)(int32_t);
  objid (*groupId)(int32_t);
  void (*removeObjectById)(int32_t id);
  void (*removeByGroupId)(int32_t id);
  std::vector<int32_t> (*getObjectsByAttr)(std::string, std::optional<AttributeValue>, std::optional<int32_t>);
  void (*setActiveCamera)(std::optional<int32_t> cameraId, std::optional<int> viewportIndex);
  std::optional<objid> (*getActiveCamera)(std::optional<int> viewportIndex);
  Transformation (*getView)();
  void (*drawText)(std::string word, float left, float top, unsigned int fontSize, bool permatext, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<std::string> fontFamily, std::optional<objid> selectionId, std::optional<float> maxWidthNdi, std::optional<ShapeOptions> shaderId);
  void (*getTextDimensionsNdi)(std::string word, float fontSizeNdi, bool ndi, std::optional<std::string> fontFamily, float* _width, float* _height);

  void (*drawRect)(float centerX, float centerY, float width, float height, bool perma, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<objid> selectionId, std::optional<std::string> texture, std::optional<ShapeOptions> shaderId);
  void (*drawLine2D)(glm::vec3 fromPos, glm::vec3 toPos, bool perma, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<objid> selectionId, std::optional<std::string> texture, std::optional<ShapeOptions> shaderId);
  int32_t (*drawLine)(glm::vec3 posFrom, glm::vec3 posTo, bool permaline, objid owner, std::optional<glm::vec4> color, std::optional<unsigned int> textureId, std::optional<unsigned int> linewidth);
  void (*freeLine)(int32_t lineid);

  std::optional<unsigned int> (*shaderByName)(std::string shaderName);
  unsigned int* (*loadShader)(std::string name, std::string path);
  void (*unloadShader)(unsigned int shader);
  void (*setShaderUniform)(unsigned int program, UniformData& uniformData);
  std::optional<unsigned int> (*getTextureSamplerId)(std::string& name);
  glm::vec2 (*getTextureSize)(std::string& name);
  void (*bindTexture)(unsigned int program, unsigned int textureUnit, unsigned int textureId);
  void (*unbindTexture)(unsigned int program, unsigned int textureUnit);

  std::optional<std::string> (*getGameObjNameForId)(int32_t id);
  std::optional<AttributeValue> (*getObjectAttribute)(int32_t id, const char* field);
  void (*renameGameObject)(int32_t id, std::string name);
  void (*setGameObjectAttr)(int32_t id, std::vector<GameobjAttribute> attrs);
  void (*setSingleGameObjectAttr)(int32_t id, const char* field, AttributeValue value);
  
  glm::vec3 (*getPhysicsVelocity)(int32_t id);
  void (*setPhysicsVelocity)(int32_t id, glm::vec3);
  void (*setUpdateDynamicBodiesPositionsBasedOnParent)(bool enabled);
  void (*setMeshEnabled)(int32_t id, bool enabled, std::vector<ViewportMeshEnablement> viewports);

  glm::vec3 (*getGameObjectPos)(int32_t index, bool world, const char* hint);
  void (*setGameObjectPosition)(int32_t index, glm::vec3 pos, bool world, Hint hint);
  glm::quat (*getGameObjectRotation)(int32_t index, bool world, const char* hint);
  void (*setGameObjectRot)(int32_t index, glm::quat rotation, bool world, Hint hint);
  glm::vec3 (*getGameObjectScale)(int32_t index, bool world);
  void (*setGameObjectScale)(int32_t index, glm::vec3 scale, bool world);
  glm::quat (*setFrontDelta)(glm::quat orientation, float deltaYaw, float deltaPitch, float deltaRoll, float delta);
  glm::vec3 (*moveRelative)(glm::vec3 pos, glm::quat orientation, float distance);
  glm::vec3 (*moveRelativeVec)(glm::vec3 posFrom, glm::quat orientation, glm::vec3 vec);
  glm::quat (*orientationFromPos)(glm::vec3 fromPos, glm::vec3 toPos);
  std::optional<objid> (*getGameObjectByName)(std::string name, objid sceneId);
  void (*applyImpulse)(int32_t index, glm::vec3 impulse);
  void (*applyImpulseRel)(int32_t index, glm::vec3 impulse);
  void (*clearImpulse)(int32_t index);
  void (*applyForce)(int32_t index, glm::vec3 force);
  void (*applyTorque)(int32_t index, glm::vec3 torque);
  std::optional<ModAABB> (*getModAABB)(int32_t index);
  std::optional<ModAABB2> (*getModAABBModel)(int32_t index);
  std::optional<PhysicsInfo> (*getPhysicsInfo)(int32_t index, bool group);
  
  std::set<std::string> (*listAnimations)(int32_t id);
  void (*playAnimation)(int32_t id, std::string animationToPlay, AnimationType animationType, std::optional<std::set<objid>> mask, int zIndex, bool invertMask, std::optional<float> holdTime);
  void (*stopAnimation)(int32_t id);
  void (*disableAnimationIds)(std::set<objid>& ids);
  void (*setAnimationPose)(int32_t id, std::string animationToPlay, float time);
  void (*clearAnimationPose)(int32_t id);
  std::optional<float> (*animationLength)(int32_t id, std::string animationToPlay);

  std::vector<std::string>(*listClips)();
  void (*playClip)(std::string, objid sceneId, std::optional<float> volume);
  void (*playClipById)(objid id, std::optional<float> volume);
  void (*stopClip)(std::string source, objid sceneId);
  void (*stopClipById)(objid id);
  void (*setSoundPitch)(objid id, std::optional<float> pitch);
  void (*setSoundVolume)(objid id, std::optional<float> volume);
  std::optional<objid> (*getClipByName)(std::string, objid sceneId);

  OneShot (*playOneshot)(objid, std::optional<glm::vec3> position, std::optional<float> volume, std::optional<float> pitch, std::optional<bool> loop, std::optional<bool> center, objid ownerId);
  void (*stopOneshot)(OneShot&);
  void (*setSoundPitchOneshot)(OneShot& source, std::optional<float> pitch);
  void (*setSoundVolumeOneshot)(OneShot& source, std::optional<float> volume);
  std::optional<float> (*getSoundLengthOneshot)(OneShot& source);
  void (*pauseOneshot)(OneShot& oneshot);
  void (*resumeOneshot)(OneShot& oneshot);

  ///////////
  std::vector<std::string> (*listResources)(std::string);
  void (*sendNotifyMessage)(std::string message, std::any value);
  double (*timeSeconds)(bool realtime);
  double (*timeElapsed)();
  int (*currentFrame)();
  bool (*saveScene)(bool includeIds, objid sceneId, std::optional<std::string> filename);
  void (*connectServer)(std::string server);
  void (*disconnectServer)();
  std::optional<objid> (*makeObjectAttr)(objid sceneId, std::string name, GameobjAttributes& attr, std::unordered_map<std::string, GameobjAttributes>& submodelAttributes);
  void (*makeParent)(objid child, objid parent);
  std::optional<objid> (*getParent)(objid id);
  std::vector<HitObject> (*raycast)(glm::vec3 pos, glm::quat direction, float maxDistance, std::optional<int> mask);
  std::vector<HitObject> (*contactTest)(objid id);
  std::vector<HitObject> (*contactTestShape)(glm::vec3 pos, glm::quat orientation, glm::vec3 scale);
  void (*saveScreenshot)(std::string);
  void (*setState)(std::string);
  glm::vec3 (*navPosition)(objid, glm::vec3 pos);
  
  // This applies to the core particle system only
  void (*emit)(objid id, std::optional<glm::vec3> initPosition, std::optional<glm::quat> initOrientation, std::optional<glm::vec3> initVelocity, std::optional<glm::vec3> initAvelocity, std::optional<objid> parentId);
  void (*setParticleState)(objid id, bool on);


  objid (*loadAround)(objid);
  void (*rmLoadAround)(objid);
  void (*generateMesh)(std::vector<glm::vec3> face, std::vector<glm::vec3> points, std::string);
  void (*generateMeshRaw)(std::vector<glm::vec3>& verts, std::vector<glm::vec2>& uvCoords, std::vector<unsigned int>& indexs, std::string);
  void (*saveModelData)(std::string mesh, std::string filepath);
  std::unordered_map<std::string, std::string> (*getArgs)();
  void (*debugInfo)(std::optional<std::string> filepath);
  void (*setWorldState)(std::vector<ObjectValue> values);
  std::vector<ObjectValue> (*getWorldState)();
  void (*setLayerState)(std::vector<StrValues> values);

  unsigned int  (*createTexture)(std::string name, unsigned int width, unsigned int height, objid ownerId);
  void (*freeTexture)(std::string name, objid ownerId);
  void (*clearTexture)(unsigned int textureId, std::optional<bool> autoclear, std::optional<glm::vec4> color, std::optional<std::string> texture);
  StatValue (*runStats)(std::string& field);
  StatValue (*statValue)(unsigned int);
  unsigned int (*stat)(std::string);
  void (*logStat)(unsigned int, StatValue amount);
  void (*installMod)(std::string layer);
  void (*uninstallMod)(std::string layer);
  std::vector<std::string> (*listMods)();
  void (*mountPackage)(const char* path);

  std::vector<objid> (*selected)();
  void (*setSelected)(std::optional<std::set<objid>> id);

  void (*click)(int button, int action);
  void (*moveMouse)(glm::vec2 ndi);

  void (*schedule)(objid id, bool realtime, float delayTimeMs, void* data, std::function<void(void*)> fn);
  FrameInfo (*getFrameInfo)();
  RotationDirection (*getCursorInfoWorld)(float ndix, float ndiy, int viewportIndex);
  void (*idAtCoordAsync)(float ndix, float ndiy, bool onlyGameObjId, std::optional<objid> textureId, std::function<void(std::optional<objid>, glm::vec2)> afterFrame);
  void (*depthAtCoordAsync)(float ndix, float ndiy, std::function<void(float)> afterFrame);

  bool (*gameobjExists)(objid id);
  std::optional<objid> (*prefabId)(objid id);

  glm::vec3 (*positionToNdi)(glm::vec3 position, int viewportIndex);

  void(*setLogEndpoint)(std::optional<std::function<void(std::string&)>>);
  const char*(*getClipboardString)();
  void (*setClipboardString)(const char*);

  bool (*downloadFile)(std::string urlStr, std::string outputFile);
  std::optional<std::string> (*downloadFileInMemory)(std::string urlStr, bool* isSuccess);
  bool (*isServerOnline)(std::string urlStr);
  std::optional<ServerConfigProperties> (*getServerConfig)(std::string urlStr,  bool* isSuccess);
  std::optional<std::string> (*getProperty)(ServerConfigProperties& config, std::string target, std::string attribute);


  bool (*saveState)(std::string);
  bool (*loadState)(std::string);

  VoxelLightingData& (*getVoxelLightingData)();
  void (*setGlobalLight)(objid);
  void (*setVoxelLighting)(int voxelCellWidth, glm::vec3 worldOffset);
  void (*applyVertexLighting)();

  std::vector<TagInfo> (*getTag)(int tag, glm::vec3 position);
  std::vector<TagInfo> (*getAllTags)(int tag);
  std::optional<OctreeMaterial> (*getMaterial)(glm::vec3 position);
  std::optional<objid> (*getMainOctreeId)();

  void (*createPhysicsBody)(objid id, ShapeCreateType option, std::optional<glm::vec3> offset);
  void (*setPhysicsOptions)(objid id, rigidBodyOpts& opts);
  void (*createFixedConstraint)(objid idOne, objid idTwo);
  void (*createPointConstraint)(objid idOne, objid idTwo);
  void (*createHingeConstraint)(objid idOne, objid idTwo);

  std::optional<int> (*physicsLayer)(objid id);

  void (*saveToJsonFile)(std::string file, std::unordered_map<std::string, std::unordered_map<std::string, JsonType>>& allValues);
  void (*saveToJsonFile2)(std::string file, std::unordered_map<std::string, JsonType>& allValues);
  std::unordered_map<std::string, std::unordered_map<std::string, JsonType>> (*loadFromJsonFile)(std::string file, bool* success);
  std::unordered_map<std::string, JsonType> (*loadFromJsonFile2)(std::string fileContent, bool* success, bool realFile);


  void (*createViewport)(int viewportIndex, float x, float y, float widthNdi, float heightNdi, ViewportOption bindingOption, std::vector<LayerOverride> layerOverride);
  void (*removeViewport)(int viewportIndex);
  std::vector<int> (*listViewports)();

  std::optional<ControlInfo2> (*getControlInfo)(int joystick);
  bool (*isKeyDown)(int key);
  bool (*isMouseButtonDown)(int button);

  std::optional<MidiFile> (*loadMidi)(std::string filename);
  void (*playMidiFile)(MidiFile& midiFile);

  std::string (*dumpDebugInfo)(bool);
  std::function<std::uint64_t(std::shared_ptr<modengine::cvm::RiscvVm>)> createScript;
  std::function<bool(std::uint64_t)> destroyScript;
  std::function<bool(std::uint64_t)> suspendScript;
  std::function<bool(std::uint64_t)> resumeScript;
  std::function<std::optional<std::string>(std::uint64_t)> scriptStatus;
  std::function<std::optional<std::string>(std::string)> compileToBinary;
  std::function<std::uint64_t(std::string)> startVmFromBinary;
};


struct CScriptBinding {
  std::string bindingMatcher;
  CustomApiBindings& api;
  std::function<void*(std::string scriptname, objid id, objid sceneId, bool isServer, bool isFreeScript)> create;
  std::function<void(std::string scriptname, objid id, void*)> remove;

  // Other callbacks
  id_func_data onFrame;
  id_func_data onFrameAfterUpdate;
  id_colposfun onCollisionEnter;
  id_colfun onCollisionExit;
  id_mousecallback onMouseCallback;
  id_mousemovecallback onMouseMoveCallback;
  id_scrollcallback onScrollCallback;
  id_onobjectSelectedFunc onObjectSelected;
  id_func_data onObjectUnselected;
  id_onobjectHoverFunc onObjectHover;
  id_funcMappingFunc onMapping;

  id_keycallback onKeyCallback;
  id_keycharcallback onKeyCharCallback;
  std::function<void(int, void*, int, bool)> onController;
  std::function<void(int, void*, int, BUTTON_TYPE, bool)> onControllerKey;

  id_stringboolFunc onCameraSystemChange;
  id_string2func onMessage;
  std::function<void(objid, void*, objid)> onObjectAdded;
  std::function<void(objid, void*, objid)> onObjectRemoved;
  std::function<void(void*)> render;
};

CScriptBinding createCScriptBinding(const char* bindingMatcher, CustomApiBindings& api);

#endif