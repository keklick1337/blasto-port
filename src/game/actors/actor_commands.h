#pragma once

namespace blasto {

class ActorSystem;
class World;

// Binds the script commands of models, characters, animation, turning and senses.
void register_actor_commands(World& world, ActorSystem& system);

}  // namespace blasto
