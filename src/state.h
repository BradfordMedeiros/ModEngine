#ifndef MOD_STATE
#define MOD_STATE

#include <string>
#include <functional>
#include "./common/util.h"
#include "./easyuse/editor.h"
#include "./easyuse/easy_use.h"
#include "./easyuse/manipulator.h"
#include "./scene/scene.h"

enum ANTIALIASING_TYPE { ANTIALIASING_NONE, ANTIALIASING_MSAA };
enum CURSOR_TYPE { CURSOR_NORMAL, CURSOR_CAPTURE, CURSOR_HIDDEN, CURSOR_DEFAULT };
enum INPUT_MODE { DISABLED, ENABLED, CAMERA_ONLY };

struct engineState {
  float engineSpeed;  // updating this during runtime is flawed and requires wholistic changes and causes crashes, but is useful enough to keep in...
  bool enablePhysics;
  bool enablePhysicsDebug;
  bool showDebug;
  bool showBones;
  int showDebugMask;
  bool isRotateSelection;
  bool freeCameraLookLocked;
  bool selectionDisabled;
  bool useDefaultCamera;
  bool moveRelativeEnabled;
  unsigned int currentScreenWidth;
  unsigned int currentScreenHeight;
  int cursorLeft;
  int cursorTop;
  int32_t currentHoverIndex;
  int32_t lastHoverIndex;
  glm::vec3 hoveredItemColor;
  glm::vec2 hoveredTexCoord;
  glm::vec2 centerTexCoord;
  std::optional<glm::vec3> hoveredColor;
  std::optional<float> currentCursorDepth;

  unsigned int activeCamera;

  std::string additionalText;
 
  ManipulatorData manipulatorState;
  ManipulatorMode manipulatorMode;
  Axis manipulatorAxis;
  objid manipulatorLineId;
  SNAPPING_MODE manipulatorPositionMode;
  bool relativePositionMode;
  bool translateMirror;
  SNAPPING_MODE rotateMode;
  SCALING_GROUP scalingGroup;
  bool snapManipulatorScales;
  bool preserveRelativeScale;

  bool firstMouse;
  float lastX;
  float lastY;
  float offsetX;
  float offsetY;
  bool mouseIsDown;
  CURSOR_TYPE cursorBehavior;
  bool shouldToggleCursor;
  bool showCursor;

  bool enableDiffuse;
  bool enableSpecular;
  bool enableAttenuation;
  bool enableVoxelLighting;
  bool visualizeVoxelLightingCells;
  bool enableShadows;
  float shadowIntensity;
  bool softShadows;
  int shadowFilterRadius;
  bool shadowTintEnabled;
  glm::vec3 shadowTint;
  bool showBoneWeight;
  bool useBoneTransform;
  int textureIndex;
  bool enableBloom;
  bool enableSsao;
  float ssaoIntensity;
  float bloomThreshold;
  float bloomAmount;
  int bloomBlurAmount;
  bool enableFog;
  float fogMinCutoff;
  float fogMaxCutoff;
  glm::vec4 fogColor;
  glm::vec3 ambient;
  
  float exposureStart;
  float oldExposure;
  float targetExposure;
  float exposure;
  bool enableExposure;
  bool enableGammaCorrection;

  bool takeScreenshot;
  std::string screenshotPath;
  
  bool multiselect;
  EditorContent editor;

  SNAPPING_MODE snappingMode;
  bool drawPoints;
  bool moveUp;
  bool cameraFast;

  int depthBufferLayer;
  bool printKeyStrokes;
  bool cullEnabled;

  bool groupSelection;

  std::string skybox;
  bool updateSkybox;
  glm::vec3 skyboxcolor;
  bool showSkybox;

  bool enableDof;

  // Rendering options 
  int swapInterval; // this is vsync
  bool fullscreen;
  bool nativeResolution;
  glm::vec2 viewportSizeNdi;
  glm::vec2 viewportoffsetNdi;
  glm::ivec2 resolution;
  glm::ivec4 savedWindowsize;
  ANTIALIASING_TYPE antialiasingMode;

  std::string windowname;
  std::string iconpath;

  int fontsize;

  int gridSize;
  EasyUseInfo easyUse;

  bool worldpaused;

  glm::vec2 infoTextOffset;

  objid forceSelectIndex;

  float volume;
  bool muteSound;
  
  INPUT_MODE inputMode;
  bool escapeQuits;

  std::optional<unsigned int> navmeshTextureId;

  RampDirection rampDirection;

  int activeTextureIndex;
  glm::ivec2 adjustedCoords;
  bool enableFrustumCulling;
  bool visualizeFrustum;

  std::optional<objid> cullingObject;
  
  bool rebuildOctreePhysicsOnEdit;

  glm::vec3 colorGrade = glm::vec3(1.f, 1.f, 1.f);
  float saturation = 0.f;
  float contrast = 1.f;
  glm::vec2 chromatic = glm::vec2(0.f, 0.f);
  float digitalAmount = 0.f;
};

engineState getDefaultState(unsigned int initialScreenWidth, unsigned int initialScreenHeight);
void setState(engineState& state, std::vector<ObjectValue>& values, float now);
void setInitialState(engineState& state, std::string file, float now, std::function<std::string(std::string)> readFile, bool disableInput);
std::vector<ObjectValue> getState(engineState& state);

#endif