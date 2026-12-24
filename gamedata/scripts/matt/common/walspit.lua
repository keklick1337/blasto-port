-- Script WALSPIT (OBJ) of the item COMMON in MATT.
-- A thing in the walls of SPORT2 and SPORT3 that the player can shoot to pieces. In spite of its name it does not spit
-- anything. object_a: who hit it. script_short_b: the explosion.
script("WALSPIT", "OBJ", function(self, s)
    -- 2: is not frozen or burnt, it dies by its own script.
    self:set_actor_flags(2 | self:get_actor_flags())
    self.collision_mask = 4
    self.no_object_collision = 1
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.gravity = 0
    self.health = 4000
    -- 2048: a target.
    self.collision_kind = 2048
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_killed, event.killed)
end)

-- A shot hit it: debris and smoke at the shot. s[-1]: who. Counts only for shots of the player (4) and spent ones
-- (4096).
function part.on_hit(self, s)
    s:reserve(1)
    self.object_a = s[-1]
    self:on_event(part.on_hit, event.hit)
    if self.object_a.collision_kind & 4100 == 0 then
        return
    end
    game.create_emitter(5, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 8, 0)
    game.create_emitter(9, self.object_a.pos_x, self.object_a.pos_y - 80, self.object_a.pos_z, 8, 0)
    game.set_emitter_color(game.create_emitter(8, self.object_a.pos_x, self.object_a.pos_y - 80, self.object_a.pos_z, 20, 0), 10, 10, 40)
end

-- Explosion, and smoke that stays for a while.
function part.on_killed(self, s)
    local _
    self.script_short_b = self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0)
    game.set_billboard_size(self.script_short_b, 100)
    game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 40, 0)
    self:play_sound(game.get_main_sound_bank(), 3)
    -- The game runs the smoke, as this actor is gone.
    local smoke_x = self.pos_x
    local smoke_y = self.pos_y
    local smoke_z = self.pos_z
    local game_object = s:with(game)
    game_object:spawn(at("smokeIt"), smoke_x, smoke_y, smoke_z)
    _ = s:end_with()
    self:remove_self_with_respawn(-1)
end
