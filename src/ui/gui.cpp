#include "./gui.h"
#include "../resources.h"

extern CustomApiBindings* mainApi;
extern GLFWwindow* window;

struct RegisteredAction {
    std::string name;
    std::function<void()> fn;
};

struct RegisteredActions {
    std::string list;
    std::vector<RegisteredAction> actions;
};

struct BufferedTextImGui {
    std::string text;
    std::optional<glm::vec2> positionNdi;
};

std::vector<RegisteredActions> registeredActionLists;
std::vector<WidgetMenuItem2> dynamicWidgets {};
std::vector<std::string> widgetLists;
std::set<int> dynamicWidgetEnabled;
std::vector<ViewMenuItem> dynamicViews;
std::optional<int> currentDynamicView;
std::vector<BufferedTextImGui> bufferedTextImGui;

std::optional<objid> getGameObjectForDetail(){
    static std::optional<objid> objectToDetail2;

    auto selectedId = mainApi -> selected();
    if (selectedId.size() > 0){
        objectToDetail2 = selectedId.at(0);
    }

    if (objectToDetail2.has_value() && !mainApi -> gameobjExists(objectToDetail2.value())){
        objectToDetail2 = std::nullopt;
    }
    
    std::string name = "[unknown]";
    if (objectToDetail2.has_value()){
        name = mainApi -> getGameObjNameForId(objectToDetail2.value()).value();
    }
    std::cout << "object to detail: " << print(objectToDetail2) << "     " << name << std::endl;
    return objectToDetail2;
}

void renderObjectDetailsWithState(bool includePanel){
    auto objectToDetail = getGameObjectForDetail();
    std::cout << "objectdetails: " << print(objectToDetail) << std::endl;
    if (objectToDetail.has_value()){
        auto exists = mainApi -> gameobjExists(objectToDetail.value());
        if (exists){
            renderObjectDetails(objectToDetail.value(), includePanel);
        }else{
            renderObjectDetails(0, includePanel);
        }
    }else{
        renderObjectDetails(0, includePanel);
    }
}

void renderScenegraphWithState(bool includePanel){
   auto selectedId = renderScenegraph("scenegraph", includePanel, getGameObjectForDetail());
   if (selectedId.has_value()){
     std::set<objid> selectedIds { selectedId.value() };
     mainApi -> setSelected(selectedIds);
   }
}

bool showNavbar = false;
void initUi(){
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

	ImGui_ImplGlfw_InitForOpenGL(window, true);
	ImGui_ImplOpenGL3_Init("#version 330");

    showNavbar = loadUiData("../afterworld/data/config/ui.json");
    loadImGuiFont(getSymbol("default-font"), resources::IMGUI_DEFAULT_FONT, 16.f);

    {
        registerWidget("Debug", "core", [](bool includePanel, std::optional<objid>, std::optional<objid>) -> void {
            renderDebug(includePanel);
        });
        registerWidget("CoreDebug", "core", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderCoreDebug(includePanel);
        });  
        registerWidget("Object Count", "core", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderObjectCount(includePanel);
        });
        registerWidget("ActiveScene", "core", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderActiveScene(includePanel, sceneId);
        });
    }

    {
        registerWidget("Object - Camera", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderCameraPanel(includePanel, objectToDetail, sceneId);
        });  
        registerWidget("Object - Sound", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderSoundPanel(includePanel, objectToDetail);
        });  
        registerWidget("Object - Light", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderLightPanel(includePanel, objectToDetail);
        });  
        registerWidget("Object - Mesh", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderMeshPanel(includePanel, objectToDetail);
        });  
        registerWidget("Particle", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderParticlePanel(includePanel, objectToDetail, sceneId);
        });  
        registerWidget("Object Type", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderObjPanel(includePanel, objectToDetail, sceneId);
        });  
        registerWidget("Object Details", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderObjectDetailsWithState(includePanel);
        });
        registerWidget("Create Obj", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderCreateObj(includePanel, sceneId);
        });
        registerWidget("Model", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderModelPanel(includePanel, sceneId);
        });   
        registerWidget("Prefab", "objects", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderPrefabPanel(includePanel, objectToDetail, sceneId);
        });
    }

    {
        registerWidget("Transform", "widgets", [](bool includePanel, std::optional<objid>, std::optional<objid>) -> void {
            renderTransformPanel(includePanel);
        });
        registerWidget("Render", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderRenderPanel(includePanel);
        });
        registerWidget("Textures", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderTextures(includePanel, objectToDetail);
        });
        registerWidget("Merge Game Objects", "widgets", [](bool includePanel, std::optional<objid>, std::optional<objid> sceneId) -> void {
            renderGameObjectMergeWidget(includePanel, sceneId);
        });
        registerWidget("Scenegraph", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderScenegraphWithState(includePanel);
        });  
        registerWidget("Render Display", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderDisplayBinding(includePanel);
        });  
        registerWidget("Font", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderFontWidget(includePanel);
        });  
        registerWidget("FontBinding", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderFontBindingWidget(includePanel);
        });  
        registerWidget("Color", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderColorWidget(includePanel);
        });
        registerWidget("Steam", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderSteamPanel(includePanel);
        });

        registerWidget("Point Mesh Generator", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderMeshPointEditorWidget(includePanel);
        });
        registerWidget("Point Orb UI Generator", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
            renderOrbUiPointEditorWidget(includePanel);
        });
          
    }

    registerView("Editor", false, { "Scenegraph" }, { "Object Details", "Object Type" }, DIVIDED_LAYOUT);
}


void registerAction(std::string name, std::string list, std::function<void()> fn){
    bool foundList = false;
    for (auto& registeredActionList : registeredActionLists){
        if (registeredActionList.list == list){
            registeredActionList.actions.push_back(RegisteredAction {
                .name = name,
                .fn = fn,
            });
            return;
        }
    }
    registeredActionLists.push_back(RegisteredActions{
        .list = list,
        .actions  = {
            RegisteredAction {
                .name = name,
                .fn = fn,
            }
        }
    });
}


void registerWidget(std::string name, std::optional<std::string> list, std::function<void(bool includePanel,  std::optional<objid> objectToDetail, std::optional<objid> sceneId)> render){
    dynamicWidgets.push_back(WidgetMenuItem2 {
        .id = getSymbol(name),
        .name = name,
        .list = list,
        .render = render,
    });

    bool alreadyHasList = false;
    for (auto& widgetList : widgetLists){
        if (!list.has_value() ||  widgetList == list.value()){
            alreadyHasList = true;
            break;
        }
    }
    if (!alreadyHasList){
        widgetLists.push_back(list.value());
    }
}
std::optional<WidgetMenuItem2*> widgetByName(std::string name){
    for (auto& widget : dynamicWidgets){
        if (name == widget.name){
            return &widget;
        }
    }
    return std::nullopt;
}

std::optional<WidgetMenuItem2*> widgetByNameSymbol(int symbol){
    for (auto& widget : dynamicWidgets){
        if (symbol == widget.id){
            return &widget;
        }
    }
    return std::nullopt;
}


void registerView(std::string name, bool hide, std::vector<std::string> leftWidgetStrs, std::vector<std::string> rightWidgetStrs, ViewType viewType){
    int id = getSymbol(name);

    std::vector<WidgetMenuItem2> leftWidgets;
    std::vector<WidgetMenuItem2> rightWidgets;
    for (auto& leftWidgetStr : leftWidgetStrs){
        auto widget = widgetByName(leftWidgetStr);
        modassert(widget.has_value(), "register view missing widget");
        leftWidgets.push_back(*widget.value());
    }
    for (auto& rightWidgetStr : rightWidgetStrs){
        auto widget = widgetByName(rightWidgetStr);
        modassert(widget.has_value(), "register view missing widget");
        rightWidgets.push_back(*widget.value());
    }

    dynamicViews.push_back(ViewMenuItem {
        .id = id,
        .hide = hide,
        .name = name,
        .type = viewType,
        .leftWidgets = leftWidgets,
        .rightWidgets = rightWidgets,
    });
}

std::optional<ViewMenuItem*> viewByName(int symbol){
    for (auto& view : dynamicViews){
        if (view.id == symbol){
            return &view;
        }
    }
    return std::nullopt;
}

std::optional<objid> currSceneId(){
    static std::optional<objid> sceneId;
    auto sceneIdValue = activeSceneId();
    if (sceneIdValue.has_value()){
        sceneId = sceneIdValue;
    }
    return sceneId;  
}

void renderNavbar(){
    if (ImGui::BeginMainMenuBar()){
        // File menu
        if (ImGui::BeginMenu("File")){
            if (ImGui::MenuItem("Exit")){
                exit(0);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")){
            bool showNone = !currentDynamicView.has_value();
            if(ImGui::MenuItem("None", nullptr, showNone)){
                currentDynamicView = std::nullopt;
            }    
            for (auto& dynamicView : dynamicViews){
                if (dynamicView.hide){
                    continue;
                }
                bool showEditor = currentDynamicView.has_value() && currentDynamicView.value() == dynamicView.id;
                if(ImGui::MenuItem(dynamicView.name.c_str(), nullptr, showEditor)){
                    currentDynamicView = dynamicView.id;
                }
            }

            ImGui::EndMenu();
        }


        for (auto& widgetList : widgetLists){
            if (ImGui::BeginMenu(widgetList.c_str())){
                if(ImGui::MenuItem("Hide All")){
                    dynamicWidgetEnabled = {};
                }
                ImGui::Separator();
                for (auto& widgetMenuItem : dynamicWidgets){
                    if (!widgetMenuItem.list.has_value() || widgetMenuItem.list.value() != widgetList){
                        continue;
                    }
                    if (ImGui::MenuItem(widgetMenuItem.name.c_str())){
                        if (dynamicWidgetEnabled.count(widgetMenuItem.id) > 0){
                            dynamicWidgetEnabled.erase(widgetMenuItem.id);
                        }else{
                            dynamicWidgetEnabled.insert(widgetMenuItem.id);
                        }
                    }
                }
                ImGui::EndMenu();
            }   
        }


        for (auto &registeredActionList : registeredActionLists){
            if (ImGui::BeginMenu(registeredActionList.list.c_str())){
                for (auto &action : registeredActionList.actions){
                    if(ImGui::MenuItem(action.name.c_str())){
                        action.fn();
                    }
                }
                ImGui::EndMenu();
            }
        }

        ImGui::EndMainMenuBar();
    }
}

void renderWidget2(WidgetMenuItem2& item, bool includePanel){
    auto sceneId = currSceneId();
    auto objectToDetail = getGameObjectForDetail();
    item.render(includePanel, objectToDetail, sceneId);
}

float sidebar(const char* title, std::vector<WidgetMenuItem2>& widgets2){
    auto color = getImGuiColor(getSymbol("editor-color"), glm::vec4(0.f, 0.f, 0.f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, color);
    ImGui::Begin(title, nullptr);
        ImVec2 size = ImGui::GetContentRegionAvail();

        for (int i = 0; i < widgets2.size(); i++){
            auto& widget = widgets2.at(i);
            ImGui::BeginChild(std::to_string(i).c_str(), ImVec2(size.x, size.y * 0.5), true);
                renderWidget2(widget, false);
            ImGui::EndChild();
        }

    float width = ImGui::GetWindowWidth();

    ImGui::End();
    ImGui::PopStyleColor();

    return width;
}

float sidebar2(const char* title, std::vector<WidgetMenuItem2>& widgets2){
    auto color = getImGuiColor(getSymbol("editor-color"), glm::vec4(0.f, 0.f, 0.f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, color);

    ImGui::Begin(title, nullptr,  ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImVec2 size = ImGui::GetContentRegionAvail();

        for (int i = 0; i < widgets2.size(); i++){
            auto& widget = widgets2.at(i);
            ImGui::BeginChild(std::to_string(i).c_str(), ImVec2(size.x, size.y * 0.5), true);
                renderWidget2(widget, false);
            ImGui::EndChild();
        }

    float width = ImGui::GetWindowWidth();

    ImGui::End();
    ImGui::PopStyleColor();
    return width;
}


void renderDividedLayout(ViewMenuItem& view){
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    float paddedOffset = viewport -> WorkSize.x * 0.005;
    float leftPaneWidth = viewport -> WorkSize.x * 0.125f;
    ImGui::SetNextWindowPos(ImVec2(viewport -> WorkPos.x - paddedOffset, viewport -> WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(leftPaneWidth , viewport -> WorkSize.y), ImGuiCond_FirstUseEver);
    sidebar(view.leftWidgets.at(0).name.c_str(), view.leftWidgets);

    static float rightPaneWidth = viewport -> WorkSize.x * 0.125f;
    ImGui::SetNextWindowPos(ImVec2(viewport -> WorkSize.x - rightPaneWidth + paddedOffset, viewport -> WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(rightPaneWidth, viewport -> WorkSize.y), ImGuiCond_FirstUseEver);
    rightPaneWidth = sidebar(view.rightWidgets.at(0).name.c_str(), view.rightWidgets);
}

void renderSplitLayout(ViewMenuItem& view, glm::vec2 additionalOffset){
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    float paddedOffset = viewport -> WorkSize.x * 0.00;
    float verticalOffset = 0.f;

    float leftPanelWidth = viewport -> WorkSize.x * 0.125f;
    float leftPanelX = viewport -> WorkPos.x - paddedOffset;
    float leftPanelXRight = leftPanelX + leftPanelWidth;

    ImGui::SetNextWindowPos(ImVec2(leftPanelX + additionalOffset.x, viewport -> WorkPos.y + verticalOffset + additionalOffset.y));
    ImGui::SetNextWindowSize(ImVec2(leftPanelWidth , viewport -> WorkSize.y), ImGuiCond_Always);
    sidebar2(view.leftWidgets.at(0).name.c_str(), view.leftWidgets);

    float rightPaneWidth = viewport -> WorkSize.x * 0.875f;
    ImGui::SetNextWindowPos(ImVec2(leftPanelXRight + additionalOffset.x, viewport -> WorkPos.y + verticalOffset + additionalOffset.y));
    ImGui::SetNextWindowSize(ImVec2(rightPaneWidth, viewport -> WorkSize.y), ImGuiCond_Always);
    rightPaneWidth = sidebar2(view.rightWidgets.at(0).name.c_str(), view.rightWidgets);  
}


void renderLayout(ViewMenuItem& dynamicView){
    if (dynamicView.type == SPLIT_LAYOUT){
        renderSplitLayout(dynamicView);
    }else if (dynamicView.type == DIVIDED_LAYOUT){
        renderDividedLayout(dynamicView);
    }
}

std::optional<std::function<void()>> additionalUserGui;

void setGuiFn(std::optional<std::function<void()>> fn){
    additionalUserGui = fn;
}

void renderUi(){
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (showNavbar){
        renderNavbar();    
    }
    

    if (currentDynamicView.has_value()){
        for (auto& dynamicView : dynamicViews){
            if (currentDynamicView.value() == dynamicView.id){
                renderLayout(dynamicView);
                break;
            }
        }
    }

    for (auto &dynamicWidget : dynamicWidgets){
        if (dynamicWidgetEnabled.count(dynamicWidget.id) > 0){
            auto color = getImGuiColor(getSymbol("widget-color"), glm::vec4(1.f, 0.f, 0.f, 1.f));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, color);
            renderWidget2(dynamicWidget, true);
            ImGui::PopStyleColor();
        }
    }

  
    if (additionalUserGui.has_value()){
        additionalUserGui.value()();
    }


    //std::cout << "imgui text: " << bufferedTextImGui.size() << std::endl;


    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(screen.x, screen.y));
    ImGui::SetNextWindowPos(ImVec2(0, 300));


    ImGui::Begin("##BufferedText", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBringToFrontOnFocus);

    std::cout << "push alert size: " << bufferedTextImGui.size() << std::endl;
    for (auto& bufferedText : bufferedTextImGui){
        if (!bufferedText.positionNdi.has_value()){
            ImGui::TextUnformatted(bufferedText.text.c_str());
        }
    }

    for (auto& bufferedText : bufferedTextImGui){
        if (!bufferedText.positionNdi.has_value()){
            continue;
        }
        auto& position = bufferedText.positionNdi.value();
        float x = position.x * screen.x;
        float y = (1.0f - position.y) * screen.y;
        auto textSize = ImGui::CalcTextSize(bufferedText.text.c_str());
        ImGui::SetCursorScreenPos(ImVec2(
            x - textSize.x * 0.5f,
            y - textSize.y * 0.5f
        ));

        ImGui::TextUnformatted(bufferedText.text.c_str());
    }


    ImGui::End();

    ImGui::Render();

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

}


void renderLayoutAlignUpCenterHorz(const char* name, WidgetMenuItem2& widget, ImVec2 ndi, ImVec2 alignment, ImVec2 size, ImVec4 color){
    ImVec2 screen = ImGui::GetIO().DisplaySize;

    ImVec2 position(screen.x * ndi.x, screen.y * (1.f - ndi.y));

    position.x -= size.x * (1.f - alignment.x);
    position.y -= size.y * alignment.y;

    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, color);
    
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);

    renderWidget2(widget, false);

    ImGui::End();

    ImGui::PopStyleColor(2);
}

void renderLayoutCenter(const char* name, WidgetMenuItem2& widget){
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImVec2 position(0.f, 0.f);

    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.f, 0.f, 1.f, 0.f));
    
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(ImVec2(screen.x, screen.y * 0.5));
    ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration);

    renderWidget2(widget, false);

    ImGui::End();
    ImGui::PopStyleColor(2);
}

void renderLayoutHalf(WidgetMenuItem2& widgetOne, WidgetMenuItem2& widgetTwo){
  ImVec2 available = ImGui::GetContentRegionAvail();

  float leftWidth = available.x * 0.325f;
  float rightWidth = available.x * 0.675f;

  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.1f, 0.1f, 1.0f, 0.f));
  ImGui::BeginChild("Left", ImVec2(leftWidth, available.y));
    renderWidget2(widgetOne, false);
  ImGui::EndChild();
  ImGui::PopStyleColor();

  ImGui::SameLine();

  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1.f, 0.0f, 0.0f, 0.f));
  ImGui::BeginChild("Right", ImVec2(rightWidth, available.y));
    renderWidget2(widgetTwo, false);
  ImGui::EndChild();
  ImGui::PopStyleColor();
}


void drawImGuiText(std::string text, std::optional<glm::vec2> positionNdi){
    bufferedTextImGui.push_back(BufferedTextImGui {
        .text = text,
        .positionNdi = positionNdi,
    });
}

void clearImGuiData(){
    bufferedTextImGui = {};
}
