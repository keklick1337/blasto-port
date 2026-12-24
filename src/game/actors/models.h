#pragma once

#include "formats/blasto/blf.h"
#include "formats/blasto/bof.h"
#include "game/world.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace blasto {

// The parsed files behind the models of a world: a cache, no state. Shared by the simulation (sizes, bones, polygons)
// and the view (pictures, vertices).
class ModelFiles {
public:
    explicit ModelFiles(const DataSource& data) : data_(data) {}

    // A model with bones, convert/models/<name>.glb or a .BOF of a mod; null when there is none.
    const fmt::SkinModel* skin(Name8 name);
    // A rigid model, from the same folder or a .BLO; null when there is none.
    const fmt::StaticModel* rigid(Name8 name);

private:
    const DataSource& data_;
    std::map<std::string, std::unique_ptr<fmt::SkinModel>, std::less<>> skins_;
    std::map<std::string, std::unique_ptr<fmt::StaticModel>, std::less<>> rigids_;
};

// What a Model entity stands for. Exactly one of the two pointers is set.
struct ModelData {
    const fmt::SkinModel* skin = nullptr;
    const fmt::StaticModel* rigid = nullptr;
    const fmt::LevelObject* object = nullptr;  // rigid: when it is one of a level's objects
    explicit operator bool() const { return skin != nullptr || rigid != nullptr; }
};

// Gives the object with a name of a loaded level. The level part sets it (ActorSystem::set_level_objects).
using LevelObjectSource = std::function<const fmt::LevelObject*(const World&, const LevelInstance&, std::string_view)>;

// Upper case, as all model names are looked up.
Name8 model_key(std::string_view name);

// Models of PRELOAD that exist with and without bones: the game loads the rigid ones first and keeps them.
inline bool is_rigid_by_name(std::string_view key) { return key == "MINE" || key == "GUN1"; }

}  // namespace blasto
