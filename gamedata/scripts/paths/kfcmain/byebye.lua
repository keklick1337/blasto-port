-- Script byeBye (OBJ) of the item KFCMAIN in PATHS.
-- Runs on an enemy that a chicken of the player has seized (script chicken): the enemy can do nothing any more and
-- hangs in the air until the chicken sends the event 30 (deflected), which takes it away for good.
script("byeBye", "OBJ", function(self, s)
    s:stop_other_scripts()
    self:remove_all_triggers()
    self.collision_kind = 0
    -- 0x30000: runs its animation (0x10000) and stays when the player is far away (0x20000).
    self:replace_sense_flags(196608)
    self.collision_mask = 0
    self.gravity = 0
    self.health = 0
    -- 1 of 4096: next to nothing is left of its speed after a frame.
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self:on_event(part.vanish, event.deflected)
    -- unknown_40 is the number of bones: only a model with bones has animations.
    if self.model.unknown_40 ~= 0 then
        self:set_anim(0)
    end
end)

-- The chicken has carried it high enough: gone, and never back.
function part.vanish(self, s)
    self:set_respawn_delay(-1)
    self:remove_self_with_respawn(-1)
end
