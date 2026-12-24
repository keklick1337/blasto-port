// The models of the disc and of the mods: bodies with bones and their animation clips, rigid objects, and the moving
// objects of a level, drawn by the port's own view into a picture of its own: turned with the mouse, as wires, with
// bones, frame by frame.
#pragma once

#include "editor/panels/host.h"
#include "editor/panels/library.h"
#include "render/frame/renderer.h"
#include "view/model_mesh.h"
#include "view/scene.h"

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct ImVec2;

namespace blasto::editor {

class ModelViewer {
public:
    ModelViewer(PanelHost& host, Library& library) : host_(host), library_(library) {}
    ~ModelViewer();
    ModelViewer(const ModelViewer&) = delete;
    ModelViewer& operator=(const ModelViewer&) = delete;

    void draw();
    sh::Result<std::string> command(std::span<const std::string> words);
    // "BLASTO", or an object of a level: "SPORT1/DOOR". False when there is none.
    bool show(std::string_view name);
    const std::string& chosen() const { return name_; }
    // Before Library::refresh(): what is drawn belongs to it.
    void forget();
    // How many polygons the last picture had; 0: nothing was drawn.
    int drawn() const { return drawn_; }

    std::function<void(const std::string& path)> on_picture;

private:
    enum class List : int { Bodies, Objects, Level };
    void draw_list();
    void draw_bar();
    void draw_view(float height);
    void draw_timeline();
    void draw_facts();
    void load();
    void pose(float frame);
    void measure();
    void aim(float aspect);
    void choose_turn(view::Camera camera, float aspect);
    void render(int width, int height);
    void draw_bones(const ImVec2& from, const ImVec2& size) const;
    void step(float seconds);
    int first_frame() const;
    int last_frame() const;

    PanelHost& host_;
    Library& library_;

    List list_ = List::Bodies;
    char search_[64] = "";
    std::string level_;
    std::string objects_of_;
    std::vector<ModelInfo> objects_;
    unsigned objects_revision_ = ~0u;
    bool scroll_ = false;

    std::string name_, loaded_;
    ModelInfo info_;
    const fmt::SkinModel* skin_ = nullptr;
    const fmt::StaticModel* rigid_ = nullptr;
    std::shared_ptr<const LevelGeometry> geometry_;  // of an object of a level
    std::vector<Clip> clips_;
    std::string error_;

    int clip_ = -1;  // -1: all frames of the file
    float frame_ = 0.f, speed_ = 1.f;
    bool playing_ = true, in_place_ = true;

    float yaw_ = 215.f, pitch_ = 12.f, zoom_ = 1.f, pan_x_ = 0.f, pan_y_ = 0.f;  // degrees
    float turn_ = 0.f, tilt_ = 0.f;  // added to yaw_ and pitch_, so that this model is seen from a side that it has
    bool turn_chosen_ = false;
    bool turning_ = false;
    bool wires_ = false, bones_ = false, floor_ = true, lit_ = true;

    std::vector<fmt::BoneTransform> bone_places_;
    std::vector<view::Vec3> positions_;
    view::Vec3 low_, high_;

    std::unique_ptr<view::ModelDrawer> drawer_;
    std::unique_ptr<view::Scene> scene_;
    sh::frame::ViewId view_{};
    int view_width_ = 0, view_height_ = 0;
    int drawn_ = 0;
};

}  // namespace blasto::editor
