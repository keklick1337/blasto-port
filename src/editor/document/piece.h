// A piece of a level by itself: what copying takes and pasting puts down, in the same level or in another one.
#pragma once

#include "editor/document/selection.h"

#include <string>
#include <string_view>
#include <vector>

namespace blasto::editor {

struct Piece {
    Vec3i pivot;  // the middle of its foot; everything below is in the coordinates of the level it is from
    std::vector<Placement> placements;
    std::vector<Object> objects;  // with their marks numbered from 0 of `marks`
    std::vector<Mark> marks;      // the paths of the objects, then single ones
    std::vector<Link> links;
    std::vector<Waypoint> waypoints;  // the chosen ones, then those its placements walk along: only for another level
    std::vector<std::int32_t> waypoint_numbers;  // of the level it is from
    std::size_t chosen_waypoints = 0;
    std::string level;
    std::vector<Polygon> polygons;  // `object` is an index into `objects`, `texture` one into `textures`
    std::vector<TextureEntry> textures;
    std::vector<std::string> effect_names;  // of the level it is from: a polygon names its script by number

    bool empty() const {
        return placements.empty() && objects.empty() && marks.empty() && links.empty() && waypoints.empty() &&
               polygons.empty();
    }
};

Piece take_piece(const Document& document, const Selection& selection);
// Puts it down with its pivot at `at`; needs a living Edit. Names of objects that are taken get a number. Placements
// that follow waypoints of the piece follow the new ones. What was made, chosen.
Selection put_piece(Document& document, const Piece& piece, const Vec3i& at);

// A name no object and no character has: at most 8 characters, "DOOR" -> "DOOR2".
std::string free_object_name(const Document& document, std::string_view like);
// The first free waypoint, kNone when all 256 are used.
Id free_waypoint(const Document& document);
// The number of a picture in the document, added when it is not there.
Id texture_in(Document& document, const TextureEntry& entry);
// The number (1..64) of an effect script in the level's list, added in a free place; 0: the list is full.
int effect_in(Document& document, std::string_view name);

}  // namespace blasto::editor
