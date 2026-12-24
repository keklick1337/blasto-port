-- Script ZLIMB (OBJ) of the item ZMAIN in PATHS.
-- One of the four limbs of the swamp boss (its parent, script ZMAIN). It moves as the boss wants; when the heart it
-- belongs to is dead it only plays animation 2. When the boss dies it falls off.
-- param_a: number of the limb, 0 to 3. param_b: its direction on the boss. script_short_a is not used.
-- Of the parent: script_short_a the animation for the limbs, script_short_b and _c the health of heart 1 and 2.
-- s[-1]: 0 = belongs to heart 1 (limbs 0 and 1), 1 = to heart 2 (limbs 2 and 3).
script("ZLIMB", "OBJ", function(self, s)
    s:reserve(1)
    s:call(at("setupAI"))
    self.draw_depth_offset = 1700
    self.collision_mask = 0
    self:on_event(part.fall_off, event.deflected)
    -- 0x10000: runs its animation.
    self:replace_sense_flags(65536)
    self:set_anim(0)
    s:set_script_name("control")
    self.script_short_a = 0
    s:wait(1)
    if self.param_a ~= 0 and self.param_a ~= 1 then
        s[-1] = 1
    else
        s[-1] = 0
    end
    while true do
        self.rot_y = self.param_b
        local body_scale = self.parent.scale_x
        self.scale_x = body_scale
        self.scale_y = body_scale
        self.scale_z = body_scale
        if s[-1] ~= 0 then
            if self.parent.script_short_c ~= 0 then
                self:set_anim(self.parent.script_short_a)
            else
                self:set_anim(2)
            end
        elseif self.parent.script_short_b ~= 0 then
            self:set_anim(self.parent.script_short_a)
        else
            self:set_anim(2)
        end
        -- Each limb follows later than the one before, so they do not move in step. The boss never asks for 7.
        if self.parent.script_short_a ~= 7 then
            s:wait(self.param_a * 8)
        end
        s:wait(1)
    end
end)

-- The boss is dead: the limb comes off, hangs there for ten frames, then falls and turns over, and is gone.
-- s[-1]: frames left.
function part.fall_off(self, s)
    s:reserve(1)
    s[-1] = 20
    self:stop_script("control")
    -- No effect in the released game.
    game.no_operation_115(5)
    game.no_operation_115(6)
    game.no_operation_115(7)
    self:detach_from_parent()
    s:wait(10)
    self:set_respawn_delay(-1)
    while true do
        s[-1] = s[-1] - 1
        if s[-1] == 0 then
            break
        end
        self.rot_x = self.rot_x + 100
        self.pos_y = self.pos_y + 50
        s:wait(1)
    end
    self:remove_self()
end
