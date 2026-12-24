// Where the eye of a player is in each picture. The simulation moves its camera 30 times a second; pictures between two
// ticks go from one place to the next, and what the player has turned since the last tick is added to each of them: the
// view follows the mouse with the picture, not with the tick. The next tick is given the same turn (PlayerInput) and
// arrives where the last picture was.
//
// The view a player turns himself (src/game/player/free_view.h) is not a place but a turn around something: the eye
// goes round Blasto on an arm. So its two moments are taken apart into what it goes round, the arm and the turn, and
// put together for each picture.
#pragma once

#include "view/scene.h"

#include <functional>

namespace blasto {
class World;
}

namespace blasto::view {

// A turn of the view, 4096 = 360 degrees, to the right and up.
struct Look {
    float yaw = 0.f, pitch = 0.f;
};

class EyeTrack {
public:
    struct Picture {
        float alpha = 1.f;     // FrameTime::alpha
        double seconds = 0.0;  // since the last picture
        Look since_tick;       // turned by the player, not yet given to a tick
        float narrow = 1.f;    // the picture's angle: times the original's projection distance
    };
    // How much of a way is free of walls, 0..1.
    using Walls = std::function<float(const Vec3& from, const Vec3& to)>;

    void reset();
    // In Phase::Picture of each tick.
    void tick(const World& world, int slot);
    Camera at(const Picture& picture, const Walls& walls);

    // The player turns this view: a turn since the last tick shows, and there is a crosshair.
    bool turns() const { return now_.turns; }
    bool cut() const { return cut_; }
    // The last tick's, as the simulation has it.
    Camera simulated() const { return now_.camera; }
    // How much nearer things are while he stands and looks (1 = as always); the hand should be as much slower.
    float zoom() const { return zoom_; }

private:
    struct Moment {
        Camera camera;  // all there is of a view that is not turned by the player
        bool turns = false, looks = false;
        Vec3 focus, held;  // what it goes round; the eye from there, as the arm sees it
        Vec3 place;        // where the simulation wants the eye to be
        Vec3 arm, look;    // angles
        float pitch = 0.f, highest_arm = 0.f;
    };
    static void turn(Moment& moment, Look by);
    static Camera camera_of(const Moment& moment);
    static Moment between(const Moment& a, const Moment& b, float t);
    static void settle(Moment& moment);  // works out `camera` from the rest

    Moment before_, now_;
    Moment last_;  // now_ of the tick before, also when a cut made before_ equal to now_
    bool fresh_ = true, cut_ = false;
    float reach_ = 1.f, reach_speed_ = 0.f;  // how far out the eye is allowed on its arm
    float zoom_ = 1.f;
};

}  // namespace blasto::view
