-- Script BLAS666 (OBJ) of the item COMMON in PATHS.
-- Evil Blasto in FORT1, a boss who can be left out. Here he waits, invisible, until he sees Blasto, appears, and the
-- scene begins (cut scene 4). The fight is the script BLAS667.
script("BLAS666", "OBJ", function(self, s)
    self.creator = self:get_self() -- so setupAI does not let him appear by teleport at once
    self.script_short_a = 0 -- evilGun: 0 = his gun is visible
    self:replace_sense_flags(65543) -- 0x10007: sees, notices who is near and in reach, runs the animation
    self:set_anim(0)
    self.gravity = 0
    self.hidden = 1
    self:on_event(part.on_sees_player, event.sees_player)
    self:on_event(part.begin_fight, event.script_33)
end)

-- He sees Blasto: comes in by teleport, gets his gun and starts the scene as actor 6.
-- The player's flag 32768 makes the guns of the enemies fail during the scene.
function part.on_sees_player(self, s)
    local previous_object_a
    game.debug_print("chase")
    self:spawn("tportin", 1)
    s:wait(1)
    self.hidden = 0
    self:spawn("evilGun")
    previous_object_a = self.object_a
    self.object_a = game.player
    self.object_a.flags = self.object_a.flags | 32768
    self.object_a = previous_object_a
    self:spawn_sibling(at("CANSTRT"), 4, 6, 1)
end

-- The scene is over (scranim sends this): Blasto can move, guns work again, the fight begins.
function part.begin_fight(self, s)
    local previous_object_a
    game.controls_locked = 0
    previous_object_a = self.object_a
    self.object_a = game.player
    self.object_a.flags = self.object_a.flags & -32769
    self.object_a = previous_object_a
    self:spawn("BLAS667")
end
