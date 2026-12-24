// Steps on the things of a level that several places of the editor offer. All need a living Edit.
#pragma once

#include "editor/document/selection.h"

#include <vector>

namespace blasto::editor {

// Everything chosen goes. A moving object takes its polygons, its placement and its path along; a waypoint is only
// emptied and a start point stays. How many things went.
int remove_chosen(Document& document, const Selection& selection);

// The path of a moving object. Its marks follow each other in the level's list, so a longer path moves to its end.
std::vector<Mark> path_of(const Document& document, Id object);
void set_path(Document& document, Id object, const std::vector<Mark>& path);

// The chosen polygons of the level become a moving object, with its place in the middle of its foot.
Id object_from(Document& document, const Polygons& polygons, const std::string& name, const std::string& script);
// And back: its polygons stay where they are, the object, its placement and its path go.
Polygons object_into_level(Document& document, Id object);

// The placement that gives a moving object its parameters, made when there is none.
Id placement_for_object(Document& document, Id object);

// The height of the ground under a place (y grows downwards), from `above` over it: a polygon that something can stand
// on. Polygons of `leave_out` do not count.
std::optional<double> floor_below(const Document& document, const Vec3d& at, double above = 200.0,
                                  const std::set<Id>* leave_out = nullptr);

}  // namespace blasto::editor
