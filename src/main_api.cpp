#include "./main_api.h"
#include "./scene/common/texture.h"
#include "./cvm/script_runtime.h"
#include "./cvm/tinycc_compiler.h"

#include <iostream>
#include <functional>
#include <utility>

extern World world;
extern RenderStages renderStages;
extern WorldTiming timings;
extern engineState state;
extern DefaultResources defaultResources;
extern Stats statistics;
extern std::queue<StringAttribute> channelMessages;
extern bool bootStrapperMode;
extern NetCode netcode;
extern DynamicLoading dynamicLoading;
extern CScriptBindingCallbacks cBindings;
extern LineData lineData;
extern Transformation viewTransform;
extern GLFWwindow* window;
extern GLFWmonitor* monitor;
extern const GLFWvidmode* mode;
extern TimePlayback timePlayback;
extern ManipulatorTools tools;
extern std::string sqlDirectory;
extern std::vector<IdAtCoords> idCoordsToGet;
extern std::vector<DepthAtCoord> depthsAtCoords;
extern std::unordered_map<unsigned int, std::vector<ShaderTextureBinding>> textureBindings; 

namespace {
std::function<void(const std::string&)> scriptEventSink;
}
extern int currentTick;
extern std::vector<ViewportSettings> viewports;
extern bool strictResourceMode;

extern std::vector<objid> objectsQueuedForRemoval;
extern std::vector<objid> groupsQueuedForRemoval;


float getTotalTime(){
  return statistics.now - statistics.initialTime;
}

float getTotalTimeGame(){
  return timePlayback.getCurrentTime() - statistics.initialTime;
}


bool gameobjExists(objid id){
  if (!idExists(world.sandbox, id)){
    return false;
  }
  auto groupId = getGroupId(world.sandbox, id); 
  for (auto idToRemove : objectsQueuedForRemoval){
    if (id == idToRemove){
      return false;
    }
  }
  for (auto idToRemove : groupsQueuedForRemoval){
    if (groupId == idToRemove){
      return false;
    }
  }
  return true;
}

std::optional<objid> getGameObjectByName(std::string name, objid sceneId){    
  return getGameObjectByNamePrefix(world, name, sceneId);
}


btRigidBody* getRigidBody(int32_t index){
  return world.rigidbodys.find(index) == world.rigidbodys.end() ? NULL : world.rigidbodys.at(index).body;
}
void applyImpulse(int32_t index, glm::vec3 impulse){
  auto rigidBody = getRigidBody(index);
  if (rigidBody != NULL){
    applyImpulse(rigidBody, impulse);
  }
}
void applyImpulseRel(int32_t index, glm::vec3 impulse){
  auto rigidBody = getRigidBody(index);
  if (rigidBody != NULL){
    auto relativeRotation = gameobjectRotation(world, index, false, "applyImpulseRel");
    glm::vec3 relativeImpulse = calculateRelativeOffset(relativeRotation, impulse, true);
    applyImpulse(rigidBody, relativeImpulse);
  }
}

void clearImpulse(int32_t index){
  auto rigidBody = getRigidBody(index);
  if (rigidBody != NULL){
    clearImpulse(rigidBody);
  }
}

void applyForce(int32_t index, glm::vec3 force){
  auto rigidBody = getRigidBody(index);
  if (rigidBody != NULL){
    applyForce(rigidBody, force);
  }
}
void applyTorque(int32_t index, glm::vec3 torque){
  auto rigidBody = getRigidBody(index);
  if (rigidBody != NULL){
    applyTorque(rigidBody, torque);
  }
}

std::optional<ModAABB> getModAABB(int32_t index){
  auto rigidBody = getRigidBody(index);
  if (rigidBody == NULL){
    return std::nullopt;
  }
  return getModAABB(rigidBody);
}

// this is incorrect
std::optional<ModAABB2> getModAABBModel(int32_t id){
  auto physicsInfo = getPhysicsInfoForGameObject(world, id, false);

  if (!physicsInfo.has_value()){
    return std::nullopt;
  }

  auto boundInfo = physicsInfo.value().boundInfo;
  float width = boundInfo.xMax - boundInfo.xMin;
  float height = boundInfo.yMax - boundInfo.yMin;
  float depth = boundInfo.zMax - boundInfo.zMin;

  auto scale = getGameObjectScale2(id, true);
  auto size = glm::vec3(width * scale.x, height * scale.y, depth * scale.z);

  ModAABB2 aabb {
    .position = glm::vec3(0.f, 0.f, 0.f),
    .size = size, 
  };

  auto bounds = toBounds(aabb);
  auto rotation = getGameObjectRotation(id, true, "getModAABBModel");
  std::vector<glm::vec3> newBoundingBox {
    rotation * bounds.topLeftFront,
    rotation * bounds.topRightFront,
    rotation * bounds.bottomLeftFront,
    rotation * bounds.bottomRightFront,
    rotation * bounds.topLeftBack,
    rotation * bounds.topRightBack,
    rotation * bounds.bottomLeftBack,
    rotation * bounds.bottomRightBack,
  };

  float minX = newBoundingBox.at(0).x;
  float maxX = newBoundingBox.at(0).x;
  float minY = newBoundingBox.at(0).y;
  float maxY = newBoundingBox.at(0).y;
  float minZ = newBoundingBox.at(0).z;
  float maxZ = newBoundingBox.at(0).z;
  for (int i = 1; i < newBoundingBox.size(); i++){
    auto& point = newBoundingBox.at(i);
    if (point.x < minX){
      minX = point.x;
    }else if (point.x > maxX){
      maxX = point.x;
    }
    if (point.y < minY){
      minY = point.y;
    }else if (point.y > maxY){
      maxY = point.y;
    }
    if (point.z < minZ){
      minZ = point.z;
    }else if (point.z > maxZ){
      maxZ = point.z;
    }
  }

  aabb.position  = getGameObjectPosition(id, true, "getModAABBModel");
  if (physicsInfo.value().offset.has_value()){
    aabb.position = aabb.position + physicsInfo.value().offset.value();
  }
  aabb.size = glm::vec3(maxX - minX, maxY - minY, maxZ - minZ);

  return aabb;
}

std::optional<PhysicsInfo> getPhysicsInfo(int32_t index, bool group){
  return getPhysicsInfoForGameObject(world, index, group);
}


std::vector<std::string> listSceneFiles(std::optional<objid> sceneId){
  if (sceneId.has_value()){
    if (!sceneExists(world.sandbox, sceneId.value())){
      return {};
    }
    return { sceneFileForSceneId(world, sceneId.value()) };
  }
  return listFilesWithExtensionsFromPackage("./res/scenes", { "rawscene" });
}

int32_t loadSceneWithId(std::string sceneFile, std::vector<std::vector<std::string>> additionalTokens, std::optional<std::string> name, std::optional<std::vector<std::string>> tags, std::optional<objid> id){
  std::cout << "INFO: SCENE LOADING: loading " << sceneFile << std::endl;
  std::vector<Token> addedTokens;
  for (auto &tokens : additionalTokens){
    addedTokens.push_back(Token{
      .target = tokens.at(0),
      .attribute = tokens.at(1),
      .payload = tokens.at(2),
    });
  }
  auto sceneToLoad = sceneFile;
  if (!strictResourceMode && !fileExistsFromPackage(sceneFile)){
    sceneToLoad = "./res/scenes/empty.p.rawscene";
    modlog("loadScene", "scene does not exist: " + sceneFile + ", using empty scene");
  }
  return addSceneToWorld(world, sceneToLoad, addedTokens, name, tags, id, std::nullopt, std::nullopt);
}

int32_t loadScene(std::string sceneFile, std::vector<std::vector<std::string>> additionalTokens, std::optional<std::string> name, std::optional<std::vector<std::string>> tags){
  return loadSceneWithId(sceneFile, additionalTokens, name, tags, std::nullopt);
}

std::optional<objid> sceneIdByName(std::string name){
  return sceneIdByName(world.sandbox, name);
}

std::optional<std::string> sceneNameById(objid id){
  return sceneNameForSceneId(world, id);
}

objid rootSceneId(){
  return rootSceneId(world.sandbox);
}

objid rootObjId(){
  std::cout << "scenegraph sceneId: " << sceneId << std::endl;

  auto rootObjId = 0;
  std::cout << "scenegraph rootObjId: " << rootObjId << std::endl;
  return rootObjId;
}
std::set<objid> childObj(objid id){
  auto& gameobjh  = getGameObjectH(world.sandbox, id); 
  return gameobjh.children;
}

std::set<int32_t> queuedUnloadScenes = {};

void unloadScene(int32_t sceneId){  
  std::cout << "INFO: SCENE LOADING: unloading " << sceneId << std::endl;
  queuedUnloadScenes.insert(sceneId);
}
void doUnloadScenes(){
  for (auto sceneId : queuedUnloadScenes){
    removeSceneFromWorld(world, sceneId);
  }
  queuedUnloadScenes = {};
}


void resetScene(std::optional<objid> sceneId){
  modassert(sceneId.has_value(), "i dont know why i allow sceneId.has_value(( = false")
    
  auto exists = sceneExists(world.sandbox, sceneId.value());
  modassert(exists, std::string("scene does not exist: ") + std::to_string(sceneId.value()))


  auto sceneFile = sceneFileForSceneId(world, sceneId.value());
  auto sceneName = sceneNameForSceneId(world, sceneId.value());
  auto sceneTags = sceneTagsForSceneId(world, sceneId.value());

  //auto parentObjId = listParentObjId(world.sandbox, sceneId.value());
  unloadScene(sceneId.value());

  // this is a hack since can't remove and readd in the same scene since duplicate name
  schedule(-1, true, 0, NULL, [sceneFile, sceneName, sceneTags, sceneId](void*) -> void {
    auto newSceneId =  sceneId.value();
    loadSceneWithId(sceneFile, {}, sceneName, sceneTags, newSceneId); // additional args get lost, maybe i should keep this data around? 
  });



  // TODO - parent this to the scene you are resetting 

  //if (parentObjId.has_value()){
  //  auto rootObjIdNewScene = rootIdForScene(world.sandbox, sceneId.value());
  //  makeParent(world.sandbox, rootObjIdNewScene, parentObjId.value());
  //}
}

bool isNotWriteProtectedFile(std::string& fileToSave){
  auto fileExtension = getPreExtension(fileToSave);
  auto allowedToSave = true;
  if (fileExtension.has_value()){
    auto extension = fileExtension.value();
    std::cout << "extension is: " << extension << std::endl;
    allowedToSave = extension != "p";
  }
  return allowedToSave;
}

bool saveScene(bool includeIds, objid sceneId, std::optional<std::string> filename){
  auto fileToSave = sceneFileForSceneId(world, sceneId);
  fileToSave = filename.has_value() ? filename.value() : fileToSave;
  std::cout << "saving scene id: " << sceneId << " to file: " << fileToSave << std::endl;
  if (isNotWriteProtectedFile(fileToSave)){
    realfiles::saveFile(fileToSave, serializeScene(world, sceneId, includeIds));
    return true;
  }
  std::cout << "WARNING: CANNOT SAVE: " << fileToSave << " because is a protected file" << std::endl;
  return false;
}

std::vector<int32_t> listScenes(std::optional<std::vector<std::string>> tags){
  auto sceneIds = allSceneIds(world.sandbox, tags);
  std::vector<objid> filteredIds;
  for (auto sceneId : sceneIds){
    if (queuedUnloadScenes.count(sceneId) == 0){
      filteredIds.push_back(sceneId);
    }
  }
  return filteredIds;
}

std::set<objid> listObjAndDescInScene(objid sceneId){
  return listObjAndDescInScene(world.sandbox, sceneId);
}
std::set<objid> getChildrenIdsAndParent(objid id){
  return getChildrenIdsAndParent(world.sandbox.mainScene, id);
}

std::vector<ScenegraphDebug> scenegraph(){
  std::vector<ScenegraphDebug> parentToChild;
  auto dotRelations = getDotRelations(world.sandbox, world.objectMapping);
  for (auto &dotRelation : dotRelations){
    if (dotRelation.parent.has_value()){
      parentToChild.push_back(ScenegraphDebug{
        .parent = dotRelation.parent.value().name,
        .parentId = dotRelation.parent.value().id,
        .child = dotRelation.child.name,
        .childId = dotRelation.child.id,
        .parentScene = dotRelation.parent.value().sceneId,
        .childScene = dotRelation.child.sceneId,
      });
    }
  }

  std::sort(parentToChild.begin(), parentToChild.end(), [](ScenegraphDebug one, ScenegraphDebug two) {
    int value = one.parent.compare(two.parent);
    if (value != 0){
      return value < 0;
    }
    return one.child.compare(two.child) < 0;
  });
  return parentToChild;
}

void createScene(std::string scenename){
  auto extension = getExtension(scenename);
  bool canSave = extension.has_value() && extension == "rawscene";
  assert(canSave);
  realfiles::saveFile(scenename, "");
}

void deleteScene(std::string scenename){
  auto extension = getExtension(scenename);
  bool canSave = extension.has_value() && extension == "rawscene";
  assert(canSave && isNotWriteProtectedFile(scenename));
  realfiles::rmFile(scenename);
}

std::vector<int32_t> getObjectsByAttr(std::string type, std::optional<AttributeValue> value, std::optional<int32_t> sceneId){
  auto objIds = listObjInScene(world.sandbox, sceneId);
  std::vector<objid> idsWithAttrs;
  for (auto id : objIds){
    auto attrValue = getObjectAttribute(world, id, type.c_str());
    if (attrValue.has_value()){
      if (value.has_value()){
        if (attrValue->index() != value->index()){
          continue;
        }
        bool matches;
        if (auto actual = std::get_if<bool>(&attrValue.value())){
          matches = *actual == std::get<bool>(value.value());
        }else if (auto actual = std::get_if<glm::vec2>(&attrValue.value())){
          matches = aboutEqual(*actual, std::get<glm::vec2>(value.value()));
        }else{
          matches = aboutEqual(attrValue.value(), value.value());
        }
        if (matches){
          idsWithAttrs.push_back(id);
        }
      }else{
        idsWithAttrs.push_back(id);
      }
    }
  }
  return idsWithAttrs;
}

std::optional<std::string> getGameObjectName(int32_t index){
  if (!idExists(world.sandbox, index)){
    return std::nullopt;
  }
  return getGameObject(world, index).name;
}

void renameGameObject(int32_t id, std::string name){
  renameGameObject(world.sandbox, id, name);
}

std::optional<AttributeValuePtr> getObjectAttributePtr(int32_t id, const char* field){
  return getObjectAttributePtr(world, id, field);
}
std::optional<AttributeValue> getObjectAttribute(int32_t id, const char* field){
  return getObjectAttribute(world, id, field);
}

void setGameObjectAttr(int32_t id, std::vector<GameobjAttribute> attrs){
  modassert(idExists(world.sandbox, id), std::string("object does not exist: ") + std::to_string(id));
  setAttributes(world, id, attrs);
}

void setSingleGameObjectAttr(int32_t id, const char* field, AttributeValue value){
  setSingleGameObjectAttr(world, id, field, value);
}

glm::vec3 getPhysicsVelocity(int32_t id){
  return physicsVelocityGet(world, id);
}
void setPhysicsVelocity(int32_t id, glm::vec3 velocity){
  physicsVelocitySet(world, id, velocity);
}

void setUpdateDynamicBodiesPositionsBasedOnParent(bool enabled){
  world.updateDynamicBodiesPositionsBasedOnParent = enabled;
}


void setMeshEnabled(int32_t id, bool enabled, std::vector<ViewportMeshEnablement> viewports){
  setMeshEnabled(world, id, enabled, viewports);
}

glm::vec3 getGameObjectPosition(int32_t index, bool isWorld, const char* hint){
  return gameobjectPosition(world, index, isWorld, hint);
}

void setGameObjectPosition(int32_t index, glm::vec3 pos, bool isWorld, Hint hint){
  physicsTranslateSet(world, index, pos, !isWorld, hint);
}

glm::vec3 getGameObjectScale(int32_t index){
  return gameobjectScale(world, index, false, "getGameObjectScale");
}
glm::vec3 getGameObjectScale2(int32_t index, bool isWorld){
  return gameobjectScale(world, index, isWorld, "getGameObjectScale2");
}
void setGameObjectScale(int32_t index, glm::vec3 scale, bool isWorld){
  modassert(isWorld, "relative set scale not yet supported");
  physicsScaleSet(world, index, scale);
}

glm::quat getGameObjectRotation(int32_t index, bool isWorld, const char* hint){
  return gameobjectRotation(world, index, isWorld, hint);
}

void setGameObjectRotation(int32_t index, glm::quat rotation, bool isWorld, Hint hint){
  physicsRotateSet(world, index, rotation, !isWorld, hint);
}


std::optional<objid> makeObjectAttr(objid sceneId, std::string name, GameobjAttributes& attributes, std::unordered_map<std::string, GameobjAttributes>& submodelAttributes){
  AttrChildrenPair attrWithChildren {
    .attr = attributes,
    .children = {},
  };

  if (idExists(world.sandbox, name, sceneId)){
    modlog("gameobj creation", std::string("object with name: ") + name + " already exists in scene: " + std::to_string(sceneId), MODLOG_WARNING);
    return std::nullopt;
  }
  return addObjectToScene(world, sceneId, name, attrWithChildren, submodelAttributes);
}

void handleCopy(){
  modlog("clipboard", "pasting objects");
  modlog("editor", std::string("copying objects from clipboard, size = ") + std::to_string(state.editor.clipboardObjs.size()));
  std::vector<objid> copiedIds;
  for (auto itemId : state.editor.clipboardObjs){
    auto copiedId = copyObjectToScene(world, itemId);
    if (!copiedId.has_value()){
      sendAlert(std::string("failure copying object: ") + std::to_string(itemId));
      continue;
    }
    copiedIds.push_back(copiedId.value());
  }
  if (!copiedIds.empty()){
    state.editor.selectedObjs = copiedIds;
    onManipulatorSelectionChanged(state.manipulatorState);
  }
}
void handleClipboardSelect(){
  auto numObject = state.editor.selectedObjs.size();
  if (numObject == 0 && state.editor.clipboardObjs.size() > 0){
    sendAlert("cleared clipboard");
  }
  else if (numObject == 1){
    sendAlert("copied object to clipboard");
  }else if (numObject > 1){
    sendAlert("copied objects to clipboard");
  }
  modlog("clipboard", "copied objects to clipboard");
  state.editor.clipboardObjs = {};
  for (auto id : state.editor.selectedObjs){
    state.editor.clipboardObjs.insert(id);
  }
}

void drawText(std::string word, float left, float top, unsigned int fontSize, bool permatext, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<std::string> fontFamily, std::optional<objid> selectionId, std::optional<float> maxWidthNdi, std::optional<ShapeOptions> shaderId){
  //std::cout << "draw text: " << word << ": perma? " << permatext << std::endl;
  addShapeData(lineData, ShapeData{
    .shapeData = TextShapeData {
      .word = word,
      .fontFamily = fontFamily,
      .fontSize = fontSize,
      .left = left,
      .top = top,
      .maxWidthNdi = maxWidthNdi,
    },
    .textureId = textureId,
    .perma = permatext,
    .ndi = ndi,
    .tint = tint.has_value() ? tint.value() : glm::vec4(1.f, 1.f, 1.f, 1.f),
    .selectionId = selectionId,
    .shader = shaderId,
  });
}

void drawText(std::string word, float left, float top, unsigned int fontSize){
  drawText(word, left, top, fontSize, false, glm::vec4(1.f, 1.f, 1.f, 1.f), std::nullopt, false, std::nullopt, std::nullopt, std::nullopt, std::nullopt);  
}
void drawTextNdi(std::string word, float left, float top, unsigned int fontSize){
  drawText(word, left, top, fontSize, false, glm::vec4(1.f, 1.f, 1.f, 1.f), std::nullopt, true, std::nullopt, std::nullopt, std::nullopt, std::nullopt);  
}


// This whole function is coupled horribly to other parts of code
void getTextDimensionsNdi(std::string word, float fontSizeNdi, bool ndi, std::optional<std::string> fontFamily, float* _width, float* _height){
  modassert(ndi, "only works with ndi for now");
  unsigned int convertedFontSize = fontSizeNdi * 1000.f * 0.5f;
  glm::vec3 offset(0.f, 0.f, 0.f);
  auto boundInfo = boundInfoForCenteredText(fontFamilyByName(fontFamily), word, 0.f, 0.f, convertedFontSize, POSITIVE_ALIGN, TextWrap { .type = WRAP_NONE, .wrapamount = 0.f }, TextVirtualization { .maxheight = -1, .offsetx = 0, .offsety = 0 }, -1, false, 0, &offset);
  *_width = boundInfo.xMax - boundInfo.xMin;
  *_height = boundInfo.yMax - boundInfo.yMin;
}

FontFamily& fontFamilyByName(std::optional<std::string> name){
  auto actualName = name.has_value() ? name.value() : "";
  for (auto &family : defaultResources.fontFamily){
    //std::cout << "Comparing " << name << " to " << family.name << std::endl;
    if (family.name == actualName){
      return family;
    }
  }
  //modassert(false, "ERROR invalid font family name: " + (name.size() == 0 ? "<empty>" : ("[" + name + "]")));
  return defaultResources.fontFamily.at(0);
}
int drawWord(GLint shaderProgram, objid id, std::string word, unsigned int fontSize, AlignType align, TextWrap wrap, TextVirtualization virtualization, UiTextCursor cursor, std::string fontFamilyName, bool drawBoundingOnly, glm::vec4 tint){
  return drawWordsRelative(shaderProgram, fontFamilyByName(fontFamilyName), fullModelTransform(world.sandbox, id), word, 0, 0, fontSize, align, wrap, virtualization, cursor.cursorIndex, cursor.cursorIndexLeft, cursor.highlightLength, drawBoundingOnly, tint, id);
}

void drawRect(float centerX, float centerY, float width, float height, bool perma, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<objid> selectionId, std::optional<std::string> texture, std::optional<ShapeOptions> shaderId){
  //std::cout << "draw text: " << word << ": perma? " << permatext << std::endl;
  addShapeData(lineData, ShapeData{
    .shapeData = RectShapeData {
      .centerX = centerX,
      .centerY = centerY,
      .width = width,
      .height = height,
      .texture = texture,
    },
    .textureId = textureId,
    .perma = perma,
    .ndi = ndi,
    .tint = tint.has_value() ? tint.value() : glm::vec4(1.f, 1.f, 1.f, 1.f),
    .selectionId = selectionId,
    .shader = shaderId,
  });
}

void drawLine2D(glm::vec3 fromPos, glm::vec3 toPos, bool perma, std::optional<glm::vec4> tint, std::optional<unsigned int> textureId, bool ndi, std::optional<objid> selectionId, std::optional<std::string> texture, std::optional<ShapeOptions> shaderId){
  addShapeData(lineData, ShapeData{
    .shapeData = LineShapeData {
      .fromPos = fromPos,
      .toPos = toPos,
    },
    .textureId = textureId,
    .perma = perma,
    .ndi = ndi,
    .tint = tint.has_value() ? tint.value() : glm::vec4(1.f, 1.f, 1.f, 1.f),
    .selectionId = selectionId,
    .shader = shaderId,
  });
}

std::set<std::string> listAnimations(int32_t id){
  std::set<std::string> animationNames;
  auto groupId = getGroupId(world.sandbox, id);
  if (world.animations.find(groupId) == world.animations.end()){
    return animationNames;
  }
  auto animations = world.animations.at(groupId);
  for (auto animation : animations){
    animationNames.insert(animation.name);
  }
  return animationNames;
}

void playAnimation(int32_t id, std::string animationToPlay, AnimationType animationType, std::optional<std::set<objid>> mask, int zIndex, bool invertMask, std::optional<float> holdTime){
  //if (!idExists(world.sandbox, id)){
  //  return;
  //}
  modassert(idExists(world.sandbox, id), std::string("play animation, id does not exist: " + std::to_string(id)));
  modlog("animation binding", std::string("play animation: ") + animationToPlay + ", for id = " + std::to_string(id));
  addAnimation(world, timings, id, animationToPlay, timeSeconds(false), animationType, mask, zIndex, invertMask, holdTime);
}

void stopAnimation(int32_t id){
  modlog("animation binding", std::string("stop animation: ") + std::to_string(id));
  removeAnimation(world, timings, id);
}

void disableAnimationIds(std::set<objid>& ids){
  disableAnimationIds(world, timings, ids);
}

void setAnimationPose(int32_t id, std::string animationToPlay, float time){
  setAnimationPose(world, id, animationToPlay, time);
}
void clearAnimationPose(int32_t id){
  clearAnimationPose(world, id);
}

std::optional<float> animationLength(int32_t id, std::string animationToPlay){
  return animationLengthSeconds(world, id, animationToPlay);
}

bool objIdInVector(std::vector<objid> ids, objid id){
  for (auto compareId : ids){
    if (compareId == id){
      return true;
    }
  }
  return false;
}

std::vector<objid> idsInGroupById(objid id){
  modassert(gameobjExists(id), "gameobj does not exist");
  // filter ids pending to be removed
  auto allIds = getIdsInGroupByObjId(world.sandbox, id);
  std::vector<objid> idsNotRemoved;
  for (auto id : allIds){
    if (!objIdInVector(objectsQueuedForRemoval, id) && !objIdInVector(groupsQueuedForRemoval, id)){
      idsNotRemoved.push_back(id);
    }
  }
  return idsNotRemoved;
}

objid groupId(objid id){
  modassert(gameobjExists(id), "gameobj does not exist");
  auto groupId = getGroupId(world.sandbox, id); 
  return groupId;
}

void removeObjectById(objid id){
  objectsQueuedForRemoval.push_back(id);
}
void removeByGroupId(int32_t idInGroup){
  groupsQueuedForRemoval.push_back(idInGroup);
}
void doRemoveQueuedRemovals(){
  for (auto id : objectsQueuedForRemoval){
    removeObjectFromScene(world, id);
  }
  objectsQueuedForRemoval = {};

  for (auto groupId : groupsQueuedForRemoval){
    removeGroupFromScene(world, groupId);
  }
  groupsQueuedForRemoval = {};
}

std::optional<objid> prefabId(objid id){
  return prefabId(world, id);
}

std::vector<std::string> listModels(){
  return listFilesWithExtensionsFromPackage("./res/models", { "obj", "dae", "gltf" });
}
std::vector<std::string> listTextures(){
  return listFilesWithExtensionsFromPackage("./res/textures", { "png", "jpg" });
}
std::vector<std::string> listSoundFiles(){
  auto mainSoundFiles = listFilesWithExtensionsFromPackage("./res/sounds", { "wav" });
  auto additionalFiles = listFilesWithExtensionsFromPackage("../gameresources/sound/", { "wav", "ogg" });

  std::vector<std::string> clips;
  for (auto& file : mainSoundFiles){
    clips.push_back(file);
  }
  for (auto& file : additionalFiles){
    clips.push_back(file);
  }
  return clips;
}

std::vector<std::string> listSceneFiles(){
  return { listFilesWithExtensionsFromPackage("./res/scenes", { "rawscene" }) };
}

std::vector<std::string> listParticlesFiles(){
  return { listFilesWithExtensionsFromPackage("./res/particles", { "efkefc" }) };
}


std::vector<std::string> listResources(std::string resourceType){
  if (resourceType == "sounds"){
    return listSoundFiles();
  }else if (resourceType == "textures"){
    return listTextures();
  }else if (resourceType == "models"){
    return listModels();
  }else if (resourceType == "scenefiles"){
    return listSceneFiles();
  }
  modassert(false, "invalid resource type: " + resourceType);
  return {};
}

void sendNotifyMessage(std::string message, std::any value){
  if (scriptEventSink) {
    scriptEventSink(message);
  }
  channelMessages.push(StringAttribute {
    .strTopic = message,
    .strValue = value,
  });
}

void setScriptEventSink(std::function<void(const std::string&)> sink) {
  scriptEventSink = std::move(sink);
}

void sendAlert(std::string message){
  sendNotifyMessage("alert", message);
}

double timeSeconds(bool realtime){
  if (realtime){
    return statistics.now;
  }
  return timePlayback.getCurrentTime();
}

double timeElapsed(){
  return timePlayback.getDeltaTime();
}

int currentFrame(){
  return currentTick;
}

std::vector<HitObject> raycastW(glm::vec3 pos, glm::quat direction, float maxDistance, std::optional<int> mask){
  return raycast(world, pos, direction, maxDistance, mask);
}

std::vector<HitObject> contactTest(objid id){
  return contactTest(world, id);
}

std::vector<HitObject> contactTestShape(glm::vec3 pos, glm::quat orientation, glm::vec3 scale){
  return contactTestShape(world.physicsEnvironment, world.rigidbodys, pos, orientation, scale);
}

glm::vec3 moveRelative(glm::vec3 posFrom, glm::quat orientation, float distance){
  return moveRelative(posFrom, orientation, glm::vec3(0.f, 0.f, -1 * distance), false);
}
glm::vec3 moveRelative(glm::vec3 posFrom, glm::quat orientation, glm::vec3 vec){
  return moveRelative(posFrom, orientation, vec, false);
}

void setNavmeshTexture(unsigned int textureId){
  state.navmeshTextureId = textureId;
}
void setTexture(objid index, std::string textureName){
  modlog("set texture", textureName);
  setTexture(world, index, textureName, setNavmeshTexture);
}
void maybeChangeTexture(int index){
  auto textureName = worldTextures(world).at(state.activeTextureIndex).textureName;
  modlog("maybe set texture", textureName);
  setTexture(world, index, textureName, setNavmeshTexture);
}

void setState(std::string stateName){
  if (stateName == "translate"){
    state.manipulatorMode = TRANSLATE;
  }else if (stateName == "scale"){
    state.manipulatorMode = SCALE;
  }else if (stateName == "rotate"){
    state.manipulatorMode = ROTATE;  
  }else if (stateName == "next_texture"){
    state.activeTextureIndex = (state.activeTextureIndex + 1) % world.textures.size();
  }else if (stateName == "prev_texture"){
    state.activeTextureIndex = state.activeTextureIndex -1;
    if (state.activeTextureIndex < 0){
      state.activeTextureIndex = (world.textures.size() - 1);
    }
  }
}

void windowPositionCallback(GLFWwindow* window, int xpos, int ypos){
  if (!state.fullscreen){
    state.savedWindowsize.x = xpos;
    state.savedWindowsize.y = ypos;
  }
}
void windowSizeCallback(GLFWwindow* window, int width, int height){
  if (!state.fullscreen){
    state.savedWindowsize.z = width; 
    state.savedWindowsize.w = height;
  }
}
void toggleFullScreen(bool fullscreen){
  if (fullscreen){
    glfwSetWindowMonitor(window, monitor, 0, 0, mode -> width, mode->height, 0);
  }else{
    glfwSetWindowMonitor(window, NULL, state.savedWindowsize.x, state.savedWindowsize.y, state.savedWindowsize.z, state.savedWindowsize.w, 0);
  }
}

void setCulling(bool cullEnabled){
  if (cullEnabled){
    glEnable(GL_CULL_FACE);  
  }else{
    glDisable(GL_CULL_FACE);  
  }
  std::cout << "culling enabled: " << state.cullEnabled << std::endl;
  sendAlert(std::string("culling toggled: ") + (cullEnabled ? "enabled" : "disabled"));
}
void setWorldState(std::vector<ObjectValue> values){
  std::vector<ObjectValue> renderStagesValues;
  std::vector<ObjectValue> otherValues;
  for (auto &value: values){
    if (value.object == "skybox" && value.attribute == "texture"){
      state.updateSkybox = true;  // this should probably be moved to the state thing
    }
    bool isRenderValue = value.object.at(0) == '$';
    if (isRenderValue){
      auto translatedObject = value.object.substr(1, value.object.size());
      value.object = translatedObject;
      renderStagesValues.push_back(value);
    }else{
      otherValues.push_back(value);
    }
  }

  auto oldFullScreen = state.fullscreen;
  auto oldCullEnabled = state.cullEnabled;
  setState(state, otherValues, statistics.now);
  if (oldFullScreen != state.fullscreen){
    toggleFullScreen(state.fullscreen);
  }
  if (oldCullEnabled != state.cullEnabled){
    setCulling(state.cullEnabled);
  }
  //// todo add updates for each state ... should check if it was changed in state maybe?
}

std::vector<ObjectValue> getWorldState(){
  return getState(state);
}

void setLayerState(std::vector<StrValues> values){
  setLayerOptions(world.sandbox.layers, values);
}

objid listSceneId(int32_t id){
  return sceneId(world.sandbox, id);
}

Transformation getCameraTransform(int viewportIndex){
  auto& viewport = getViewport(viewportIndex);
  if (state.useDefaultCamera || !viewport.activeCameraObj.has_value()){
    return defaultResources.defaultCamera.transformation;
  }

  auto cameraExists = idExists(world.sandbox, viewport.activeCameraObj.value());
  modassert(cameraExists, std::string("camera does not exist: ") + std::to_string(viewport.activeCameraObj.value()));
  return gameobjectTransformation(world, viewport.activeCameraObj.value(), true, "getCameraTransform");
}

Transformation getCullingTransform(int viewportIndex){
  if (state.cullingObject.has_value()){
    return gameobjectTransformation(world, state.cullingObject.value(), true, "culling transform");
  }
  return getCameraTransform(viewportIndex);
}

void maybeResetCamera(int32_t id, ViewportSettings& viewport){
  if (viewport.activeCameraObj.has_value() &&  id == viewport.activeCameraObj.value()){
    viewport.activeCameraObj = std::nullopt;
    viewport.activeCameraData = NULL;
    std::cout << "active camera reset" << std::endl;
  }
}
void setActiveCamera(std::optional<int32_t> cameraIdOpt, std::optional<int> viewportIndex){
  auto index = viewportIndex.has_value() ? viewportIndex.value() : getDefaultViewport().index;
  auto& viewport = getViewport(index);

  if (!cameraIdOpt.has_value()){
    if (viewport.activeCameraObj.has_value()){
      auto currCameraId = viewport.activeCameraObj.value();
      maybeResetCamera(currCameraId, viewport);
    }
    return;
  }
  auto cameraId = cameraIdOpt.value();
  auto cameraIndexs = getAllCameraIndexs(world.objectMapping);
  if (! (std::find(cameraIndexs.begin(), cameraIndexs.end(), cameraId) != cameraIndexs.end())){
    std::cout << "index: " << cameraId << " is not a valid index" << std::endl;
    auto objectExists  = idExists(world.sandbox, cameraId);
    if (!objectExists){
      modassert(false, "invalid camera - id does not exist");
    }
    if (objectExists){
      modassert(false, std::string("invalid camera - id does not exist: ") + getGameObject(world.sandbox, cameraId).name);
    }
    return;
  }


  state.useDefaultCamera = false;
  viewport.activeCameraObj = cameraId;

  viewport.activeCameraData = &getCamera(world, cameraId);
  //cBindings.onCameraSystemChange(state.activeCameraObj -> name, state.useDefaultCamera);
  std::cout << "set active camera to id: " << cameraId << std::endl;
  std::cout << "camera data: " << viewport.activeCameraData -> enableDof << ", " << viewport.activeCameraData -> minBlurDistance << ", " << viewport.activeCameraData -> maxBlurDistance << std::endl;
}

std::optional<objid> getActiveCamera(std::optional<int> viewportIndex){
  auto& viewport = getViewport(viewportIndex.has_value() ? viewportIndex.value() : 0);
  return viewport.activeCameraObj;
}

Transformation getView(){
  return viewTransform;
}

void nextCamera(ViewportSettings& viewport){
  auto cameraIndexs = getAllCameraIndexs(world.objectMapping);
  if (cameraIndexs.size() == 0){  // if we do not have a camera in the scene, we use default
    viewport.activeCameraObj = std::nullopt;
    viewport.activeCameraData = NULL;
    return;
  }

  state.activeCamera = (state.activeCamera + 1) % cameraIndexs.size();
  int32_t activeCameraId = cameraIndexs.at(state.activeCamera);
  setActiveCamera(activeCameraId, viewport.index);
}

void moveCamera(glm::vec3 offset){
  auto& viewport = getDefaultViewport();

  if (!viewport.activeCameraObj.has_value()){
    defaultResources.defaultCamera.transformation.position = moveRelative(defaultResources.defaultCamera.transformation.position, defaultResources.defaultCamera.transformation.rotation, glm::vec3(offset), false);
  }else{
    auto cameraLocalTransform = gameobjectTransformation(world, viewport.activeCameraObj.value(), false, "move camera");
    setGameObjectPosition(viewport.activeCameraObj.value(), moveRelative(cameraLocalTransform.position, cameraLocalTransform.rotation, glm::vec3(offset), false), true, Hint{ .hint = "moveCamera" });
  }
}

void moveCameraAbs(glm::vec3 position){
  auto& viewport = getDefaultViewport();

  if (!viewport.activeCameraObj.has_value()){
    defaultResources.defaultCamera.transformation.position = position;
  }else{
    setGameObjectPosition(viewport.activeCameraObj.value(), position, true, Hint{ .hint = "moveCameraAbs" });
  }
}

void moveDefaultCameraAbs(glm::vec3 position){
  defaultResources.defaultCamera.transformation.position = position;
}

void rotateCamera(float xoffset, float yoffset){
  auto& viewport = getDefaultViewport();

  if (!viewport.activeCameraObj.has_value()){
    defaultResources.defaultCamera.transformation.rotation = setFrontDelta(defaultResources.defaultCamera.transformation.rotation, xoffset, yoffset, 0, 0.1);
  }else{
    auto cameraRelativeRotation = gameobjectRotation(world, viewport.activeCameraObj.value(), false, "rotate camera");
    setGameObjectRotation(viewport.activeCameraObj.value(), setFrontDelta(cameraRelativeRotation, xoffset, yoffset, 0, 0.1), true, Hint { .hint = "mainApi - rotateCamera" });
  }
}
void setCameraRotation(glm::quat orientation){
  auto& viewport = getDefaultViewport();

  if (!viewport.activeCameraObj.has_value()){
    defaultResources.defaultCamera.transformation.rotation = orientation;
  }else{
    setGameObjectRotation(viewport.activeCameraObj.value(), orientation, true, Hint { .hint = "mainApi - setCameraRotation" });
  }
}

void setDefaultCameraRotation(glm::quat orientation){
  defaultResources.defaultCamera.transformation.rotation = orientation;
}

///////////////////////

void playSoundState(objid id, std::optional<float> volume){
  playSoundState(world.objectMapping, id, volume); 
}

void setSoundPitch(objid id, std::optional<float> pitch){
  auto soundObj = getSoundObj(world.objectMapping, id);
  if (soundObj != NULL){
    setSoundPitch(soundObj -> source, pitch.has_value() ? pitch.value() : 1.f);
    return;
  }
  modassert(false, "no sound object setSoundPitch");
}

void setSoundVolume(objid id, std::optional<float> volume){
  auto soundObj = getSoundObj(world.objectMapping, id);
  if (soundObj != NULL){
    setSoundVolume(soundObj -> source, volume.has_value() ? volume.value() : 1.f);
    return;
  }
  modassert(false, "no sound object setSoundVolume");  
}

std::optional<objid> getClipByName(std::string name, objid sceneId){
  auto gameobj = getGameObjectByName(name, sceneId);
  if (gameobj.has_value()){
    return gameobj.value();
  }
  return std::nullopt;
}

void playSoundState(std::string source, objid sceneId, std::optional<float> volume){
  std::cout << "Info: play sound: " << source << std::endl;
  auto gameobj = getGameObjectByName(source, sceneId);
  if (gameobj.has_value()){
    playSoundState(world.objectMapping, gameobj.value(), volume); 
  }else{
    std::cout << "ERROR: no source named: " << source << " in scene: " << sceneId << std::endl;
    assert(false);
  }
}

void stopSoundState(std::string source, objid sceneId){
  std::cout << "Info: stop sound: " << source << std::endl;
  auto gameobj = getGameObjectByName(source, sceneId);
  if (gameobj.has_value()){
    stopSoundState(world.objectMapping, gameobj.value()); 
  }else{
    std::cout << "ERROR: no source named: " << source << " in scene: " << sceneId << std::endl;
    //assert(false);
  }
}
void stopSoundStateById(objid id){
  stopSoundState(world.objectMapping, id); 
}

OneShot playOneshot(objid id, std::optional<glm::vec3> position, std::optional<float> volume, std::optional<float> pitch, std::optional<bool> loop, std::optional<bool> center, objid ownerId){
  auto soundObj = getSoundObj(world.objectMapping, id);
  if (soundObj != NULL){
    auto buffer = getBufferFromSource(soundObj -> source);
    auto targetPosition = position.has_value() ? position.value() :  getGameObjectPosition(id, true, "playOneshot");
    auto targetVolume = volume.has_value() ? volume.value() : soundObj -> volume;
    bool shouldLoop = loop.has_value() ? loop.value() : soundObj -> loop;
    bool shouldCenter = center.has_value() ? center.value() : soundObj -> center;
    return OneShot { .source = playSourceOneshot(buffer, targetPosition, targetVolume, pitch, shouldLoop, shouldCenter, ownerId) };
  }
  modassert(false, "playOneshot id does not exist");
  return OneShot { .source = 0 };
}
void stopOneshot(OneShot& oneShot){
  removeOneshot(oneShot.source);
}

void setSoundPitchOneshot(OneShot& oneShot, std::optional<float> pitch){
  modassert(isCurrentOneshot(oneShot.source), "not a oneshot sound");
  setSoundPitch(oneShot.source, pitch.has_value() ? pitch.value() : 1.f);
}

void setSoundVolumeOneshot(OneShot& oneShot, std::optional<float> volume){
  modassert(isCurrentOneshot(oneShot.source), "not a oneshot sound");
  setSoundVolume(oneShot.source, volume.has_value() ? volume.value() : 1.f);
}

std::optional<float> getSoundLengthOneshot(OneShot& oneShot){
  if(!isCurrentOneshot(oneShot.source)){
    return std::nullopt;
  }
  return getSoundLength(oneShot.source);
}

void pauseOneshot(OneShot& oneShot){
  modassert(isCurrentOneshot(oneShot.source), "pauseOneshot not a oneshot sound");
  pauseSound(oneShot.source);
}
void resumeOneshot(OneShot& oneShot){
  modassert(isCurrentOneshot(oneShot.source), "resumeOneshot not a oneshot sound");
  resumeSound(oneShot.source);
}

//////////////////



std::string activeTextureName(int activeTextureIndex, std::unordered_map<std::string, TextureRef> worldTextures){
  int currentTextureIndex = 0;
  for (auto [name, _] : worldTextures){
    if (currentTextureIndex >= activeTextureIndex){
        std::cout << "active texture name: " << name << std::endl;
      return name;
    }
    currentTextureIndex++;
  }
  assert(false);
}

unsigned int activeTextureId(){
  return world.textures.at(activeTextureName(state.activeTextureIndex, world.textures)).texture.textureId;
}

void emit(objid id, std::optional<glm::vec3> initPosition, std::optional<glm::quat> initOrientation, std::optional<glm::vec3> initVelocity, std::optional<glm::vec3> initAvelocity, std::optional<objid> parentId){
  emit(world, id, NewParticleOptions {
    .position = initPosition,
    .orientation = initOrientation,
    .velocity = initVelocity,
    .angularVelocity = initAvelocity, 
    .parentId = parentId,
  });
}

void setParticleState(objid id, bool on){
  auto emitter = getEmitter(world.objectMapping, id);
  modassert(emitter, "emitter does not exist");
  if (emitter -> effekseerEffect.has_value()){
    if (on){
      auto emitterPosition = getGameObjectPosition(id, true, "setParticleState");
      playEffect(emitter -> effekseerEffect.value(), emitterPosition);
    }else{
      stopEffect(emitter -> effekseerEffect.value());
    }
  }else{
    modassert(false, "setParticleState not yet implemented for non-effekseer particles");
  }
}

objid addLoadingAround(objid id){
  return addLoadingAround(dynamicLoading, id);
}
void removeLoadingAround(objid id){
  removeLoadingAround(dynamicLoading, id);
}

void makeParent(objid child, objid parent){
  makeParent(world.sandbox, child, parent);
}

std::optional<objid> getParent(objid id){
  if (!idExists(world.sandbox, id)){
    modassert(false, std::string("id does not exist: " + std::to_string(id)));
  }
  return getParent(world.sandbox, id);
}

void createGeneratedMesh(std::vector<glm::vec3> face, std::vector<glm::vec3> points, std::string destMesh){
  createGeneratedMesh(world, face, points, destMesh);
}
void createGeneratedMeshRaw(std::vector<glm::vec3>& verts, std::vector<glm::vec2>& uvCoords, std::vector<unsigned int>& indexs, std::string destMesh){
  createGeneratedMeshRaw(world, verts, uvCoords, indexs, destMesh);
}

void saveModelData(std::string mesh, std::string filepath){
  saveModelData(world, mesh, filepath);
}

objid addLineNextCycle(glm::vec3 fromPos, glm::vec3 toPos, bool permaline, objid owner, std::optional<glm::vec4> color, std::optional<unsigned int> textureId, std::optional<unsigned int> linewidth){
  return addLineToNextCycleTint(lineData, fromPos, toPos, permaline, owner, color, textureId, linewidth);
}

objid addLineNextCyclePhysicsDebug(glm::vec3 fromPos, glm::vec3 toPos, bool permaline, objid owner){
  return addLineToNextCycle(lineData, fromPos, toPos, permaline, owner, GREEN, std::nullopt);
}
void drawLine(glm::vec3 point1, glm::vec3 point2){
  glm::vec3 offset(-20.f, -27.f, 70.f);
  addLineNextCyclePhysicsDebug(point1 + offset, point2 + offset,  false, 0);
}
glm::vec3 navPosition(objid id, glm::vec3 target){
  return aiNavigate(world, id, target, drawLine).value();
}

void takeScreenshot(std::string filepath){
  state.takeScreenshot = true;
  state.screenshotPath = filepath;
}


std::vector<UserTexture> userTextures;
std::vector<UserTexture> textureIdsToRender(){
  return userTextures;
}

UserTexture* userTextureById(unsigned int id){
  for (auto &userTexture : userTextures){
    if (userTexture.id == id){
      return &userTexture;
    }
  }
  assert(false);
  return NULL;
}

unsigned int createTexture(std::string name, unsigned int width, unsigned int height, objid ownerId){
  MODTODO("create texture -> use ownership id of the script being used");
  std::cout << "create texture: " << name << std::endl;
  auto selectionTextureId = loadTextureWorldSelection(world, name +"_selection_texture", ownerId, width, height, std::nullopt).textureId;
  auto textureID = loadTextureWorldSelection(world, name, ownerId, width, height, selectionTextureId).textureId;
  userTextures.push_back(UserTexture{
    .id = textureID,
    .ownerId = ownerId,
    .selectionTextureId = selectionTextureId,
    .autoclear = false,
    .shouldClear = true,
    .clearTextureId = std::nullopt,
    .clearColor = glm::vec4(0.f, 0.f, 0.f, 0.f),
  });

  modlog("create-texture", "number of textures: " + std::to_string(userTextures.size()));
  return textureID;
}

void freeTexture(std::string name, objid ownerId){
  auto textureId = world.textures.at(name).texture.textureId;
  int selectionTextureId = -1;

  std::vector<UserTexture> remainingTextures;
  for (auto userTexture : userTextures){
    if (userTexture.id != textureId){
      remainingTextures.push_back(userTexture);
    }else{
      selectionTextureId = userTexture.selectionTextureId;
    }
  }
  userTextures = remainingTextures;
  freeTextureRefsIdByOwner(world, ownerId, textureId);
  modassert(selectionTextureId > 0, "selectionTextureId not found");
  freeTextureRefsIdByOwner(world, ownerId, selectionTextureId);
}
void freeTexture(objid ownerId){
  std::vector<UserTexture> remainingTextures;
  for (auto userTexture : userTextures){
    if (userTexture.ownerId != ownerId){
      remainingTextures.push_back(userTexture);
    }
  }
  userTextures = remainingTextures;
  freeTextureRefsByOwner(world, ownerId);
}

// clear texture, should automatically load texture
void clearTexture(unsigned int textureId, std::optional<bool> autoclear, std::optional<glm::vec4> color, std::optional<std::string> texture){
  modassert(!(autoclear.has_value() && !autoclear.value()), "autoclear set to false, which means always don't clear, probably meant std::nullopt to not set autoclear to mean neverclear");
  UserTexture& userTex = *userTextureById(textureId);
  std::optional<unsigned int> clearTextureId = std::nullopt;
  if (texture.has_value()){
    std::cout << "texture: " << texture.value() << std::endl;
    clearTextureId = world.textures.at(texture.value()).texture.textureId;
    userTex.clearColor = glm::vec4(1.f, 1.f, 1.f, 1.f);
  }
  userTex.clearTextureId = clearTextureId;
  
  if (color.has_value()){
    userTex.clearColor = color.value();
  }
  if (!autoclear.has_value()){
    userTex.shouldClear = true;
    return;
  }
  userTex.autoclear = autoclear.value();
}

void markUserTexturesCleared(){
  for (auto &userTexture : userTextures){
    userTexture.shouldClear = false;
  }
}

extern std::unordered_map<std::string, std::string> args;
std::unordered_map<std::string, std::string> getArgs(){
  return args;
}

void setLogEndpoint(std::optional<std::function<void(std::string&)>> fn){
  modlogSetLogEndpoint(fn);
  modlog("logging", std::string("custom logEndpoint set: ") + std::string(fn.has_value() ? "true" : "false"));
}

const char* getClipboardString(){
  return glfwGetClipboardString(window); 
  return NULL;
}

void setClipboardString(const char* string){
  // this is really slow for some reason 
  glfwSetClipboardString(window, string);
}

void sendManipulatorEvent(MANIPULATOR_EVENT event){
  onManipulatorEvent(state.manipulatorState, tools, event);
}

bool saveState(std::string){
  modassert(false, "save state not yet implemented");
  return false;
}
bool loadState(std::string){
  modassert(false, "load state not yet implemented");
  return false;
}

void setSelected(std::optional<std::set<objid>> ids){
  state.editor.selectedObjs = {};
  for (auto id : ids.value()){
    if (getManipulatorId(state.manipulatorState) == id){
      continue;
    }
    setSelectedIndex(state.editor, id, !state.multiselect);
  }
}

std::optional<unsigned int> getTextureSamplerId(std::string& texturepath){
  return world.textures.at(texturepath).texture.textureId;
}

glm::vec2 getTextureSize(std::string& texturepath){
  auto textureSize = getTextureSizeInfo(world.textures.at(texturepath).texture);
  return glm::vec2((float)textureSize.width, (float)textureSize.height);
}



void bindTexture(unsigned int program, unsigned int textureUnit, unsigned int textureId){
  if (textureBindings.find(program) == textureBindings.end()){
    textureBindings[program] = {};
  }
  textureBindings.at(program).push_back(ShaderTextureBinding {
    .textureUnit = textureUnit,
    .textureId = textureId,
  });
}
void unbindTexture(unsigned int program, unsigned int textureUnit){
  std::vector<ShaderTextureBinding> remaining;
  for (auto &textureBinding : textureBindings.at(program)){
    if (textureBinding.textureUnit == textureUnit){
      continue;
    }
    remaining.push_back(textureBinding);
  }
  textureBindings.at(program) = remaining;
}


void idAtCoordAsync(float ndix, float ndiy, bool onlyGameObjId, std::optional<objid> textureId, std::function<void(std::optional<objid>, glm::vec2)> afterFrame){
  idCoordsToGet.push_back(IdAtCoords {
    .ndix = ndix,
    .ndiy = ndiy,
    .onlyGameObjId = onlyGameObjId,
    .result = std::nullopt,
    .resultUv = glm::vec2(0.f, 0.f),
    .textureId = textureId,
    .afterFrame = afterFrame,
  });
}

void depthAtCoordAsync(float ndix, float ndiy, std::function<void(float)> afterFrame){
  depthsAtCoords.push_back(DepthAtCoord {
    .ndix = ndix,
    .ndiy = ndiy,
    .afterFrame = afterFrame,
  });
}

std::vector<TagInfo> getTag(int tag, glm::vec3 position){
  return getTag(world, tag, position);
}

std::vector<TagInfo> getAllTags(int tag){
  return getAllTags(world, tag);;
}

std::optional<OctreeMaterial> getMaterial(glm::vec3 position){
  return getMaterial(world, position);
}

std::optional<objid> getMainOctreeId(){
  objid id = 0;
  GameObjectOctree* octreeObject = getMainOctree(world, &id);
  if (id == 0){
    return std::nullopt;
  }
  return id;
}

void createPhysicsBody(objid id, ShapeCreateType option, std::optional<glm::vec3> offset){
  createPhysicsBody(world, id, option, offset);
}

void setPhysicsOptions(objid id, rigidBodyOpts& opts){
  setPhysicsOptions(world, id, opts);
}

void createFixedConstraint(objid idOne, objid idTwo){
  createFixedConstraint(world, idOne, idTwo);
}

void createPointConstraint(objid idOne, objid idTwo){
  createPointConstraint(world, idOne, idTwo);
}

void createHingeConstraint(objid idOne, objid idTwo){
  createHingeConstraint(world, idOne, idTwo);
}

std::optional<int> physicsLayer(objid id){
  return physicsLayer(world, id);
}

void saveToJsonFile(std::string file, std::unordered_map<std::string, std::unordered_map<std::string, JsonType>>& allValues){
  auto serializedData = saveToJson(allValues);
  realfiles::saveFile(file, serializedData);
}
void saveToJsonFile2(std::string file, std::unordered_map<std::string, JsonType>& allValues){
  auto serializedData = saveToJson2(allValues);
  realfiles::saveFile(file, serializedData);
}
std::unordered_map<std::string, std::unordered_map<std::string, JsonType>> loadFromJsonFile(std::string file, bool* success){
  if (!realfiles::fileExists(file)){
    *success = false;
    return {};
  }
  auto fileContent = realfiles::doLoadFile(file);
  auto values = loadFromJson(fileContent, success);
  return values;
}

std::unordered_map<std::string, JsonType> loadFromJsonFile2(std::string file, bool* success, bool realFile){
  auto fileContent = realFile ? realfiles::doLoadFile(file) : readFileOrPackage(file);
  auto values = loadFromJson2(fileContent, success);
  return values; 
}

std::optional<ViewportSettings*> getViewportInternal(int index){
  for (auto &viewport : viewports){
    if (viewport.index == index){
      return &viewport;
    }
  }
  return std::nullopt;
}

void createViewport(int viewportIndex, float x, float y, float widthNdi, float heightNdi, ViewportOption bindingOption, std::vector<LayerOverride> layerOverride){
  auto viewport = getViewportInternal(viewportIndex);
  if (!viewport.has_value()){
    viewports.push_back(ViewportSettings {
      .index = viewportIndex,
      .x = x,
      .y = y,

      .widthNdi = widthNdi,
      .heightNdi = heightNdi,
      .bindingOption = bindingOption,

      .activeCameraObj = std::nullopt,
      .activeCameraData = NULL,

      .layerOverride = layerOverride,
    });
    viewport = getViewportInternal(viewportIndex);
    modassert(viewport.has_value(), "just added viewport but did not retrieve it");
  }

  ViewportSettings& viewportSettings = *viewport.value();
  viewportSettings.x = x;
  viewportSettings.y = y;
  viewportSettings.widthNdi = widthNdi;
  viewportSettings.heightNdi = heightNdi;
  viewportSettings.bindingOption = bindingOption;
}

void removeViewport(int viewportIndex){
  std::vector<ViewportSettings> newViewports;
  for (auto& viewport : viewports){
    if (viewport.index != viewportIndex){
      newViewports.push_back(viewport);
    }
  }
  viewports = newViewports;
}

std::vector<int> listViewports(){
  std::vector<int> viewportIndexs;
  for (auto& viewport : viewports){
    viewportIndexs.push_back(viewport.index);
  }
  return viewportIndexs;
}

ViewportSettings& getDefaultViewport(){
  auto viewport = getViewportInternal(0);
  modassert(viewport.has_value(), "no default viewport");
  return *viewport.value();
}

ViewportSettings& getViewport(int index){
  auto viewport = getViewportInternal(index);
  modassert(viewport.has_value(), "no viewport");
  return *viewport.value();
}

void applyVertexLighting(){
  updateMeshLighting(world);
}

std::uint64_t createScript(modengine::scripting::ScriptRuntime& runtime, std::shared_ptr<modengine::cvm::RiscvVm> vm){
  return modengine::scripting::create(runtime, std::move(vm));
}

bool destroyScript(modengine::scripting::ScriptRuntime& runtime, std::uint64_t id){
  return modengine::scripting::destroy(runtime, id);
}

bool suspendScript(modengine::scripting::ScriptRuntime& runtime, std::uint64_t id){
  return modengine::scripting::suspend(runtime, id);
}

bool resumeScript(modengine::scripting::ScriptRuntime& runtime, std::uint64_t id){
  return modengine::scripting::resume(runtime, id);
}

std::optional<std::string> scriptStatus(modengine::scripting::ScriptRuntime& runtime, std::uint64_t id){
  auto found = runtime.scripts.find(id);
  if (found == runtime.scripts.end() || !found->second){
    return std::nullopt;
  }
  const auto& vm = *found->second;
  if (vm.error){
    return "Fault: " + *vm.error;
  }
  return vm.isHalted ? "Finished" : "Running";
}

std::optional<std::string> compileToBinary(std::string source){
  std::string error;
  auto binary = modengine::cvm::tinycc::compile(source, error);
  if (!binary){
    std::cerr << "Script compilation failed: " << error << std::endl;
  }
  return binary;
}

std::uint64_t startVmFromBinary(modengine::scripting::ScriptRuntime& runtime, std::string binary){
  modengine::scripting::VmLimits limits;
  limits.memoryBytes = 128 * 1024;
  auto vm = std::make_shared<modengine::cvm::RiscvVm>();
  modengine::cvm::init(*vm, std::move(binary), std::cout, limits);
  return createScript(runtime, std::move(vm));
}