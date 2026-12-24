-- Script dobabe (OBJ) of the item BABES in DYLAN.
-- One of the five babes on show in the gallery VIEW BABES ("loadbab" makes and places them). She turns with left and
-- right, dances with X and circle; the one in the middle also changes the babes with L1 and R1.
-- script_int_a: turn in each frame, script_int_b and script_int_d: her z and x, script_int_c: never read,
-- shot_code: 1 = she is the one in the middle.
script("dobabe", "OBJ", function(self, s)
    self.screen_space = 1
    self.rot_x = 0
    self.rot_y = 2048 -- half a turn: she faces the camera
    self.rot_z = 0
    self.draw_depth_offset = 0
    self.script_int_b = self.pos_z
    self.script_int_c = self.pos_z
    self.script_int_d = self.pos_x
    self.scale_x = 5120 -- 4096 = 1.0
    self.scale_y = 3328
    self.scale_z = 4096
    self:on_event(part.on_left_pressed, event.left_pressed, 1)
    self:on_event(part.on_right_pressed, event.right_pressed, 1)
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    self.shot_code = 0
    if self.pos_x == 0 then
        -- Only the middle one listens to these two, or the number would change five times.
        self:on_event(part.on_l1_pressed, event.l1_pressed)
        self:on_event(part.on_r1_pressed, event.r1_pressed)
        self.shot_code = 1
    end
    self:on_event(part.on_cross_pressed, event.cross_pressed, 1)
    self:on_event(part.on_circle_pressed, event.circle_pressed, 1)
    self:spawn(part.turn_on_her_place)
    self:spawn(part.talk_now_and_then)
    self:replace_sense_flags(65536) -- 0x10000: the game runs her animation
    self:set_anim(0)
end)

-- "babekil" is set to 1 when the next five babes are ready: the old ones go. s[-1]: its value.
function part.on_shared_value_changed(self, s)
    local found
    s:reserve(1)
    found, s[-1] = self:get_shared_value("babekil", 0)
    if found ~= 0 then
        if s[-1] ~= 0 then
            s:wait(2)
            self:remove_self()
        end
    end
end

-- One babe back. s[-1]: "babenum", the number (0 to 7) of the babe farthest to the left.
function part.on_l1_pressed(self, s)
    local _
    s:reserve(1)
    -- "chgbabe" runs already: the change is under way.
    if self:signal_script("chgbabe") ~= 0 then
        return
    end
    s:set_script_name("chgbabe")
    _, s[-1] = self:get_shared_value("babenum", 0)
    self:set_shared_value("babenum", 0, s[-1] - 1 & 7)
    self:remove_trigger(event.l1_pressed)
    self:remove_trigger(event.r1_pressed)
    self:spawn("loadbab", 1)
    s:wait(1)
end

-- One babe on; otherwise like on_l1_pressed.
function part.on_r1_pressed(self, s)
    local _
    s:reserve(1)
    if self:signal_script("chgbabe") ~= 0 then
        return
    end
    s:set_script_name("chgbabe")
    _, s[-1] = self:get_shared_value("babenum", 0)
    self:set_shared_value("babenum", 0, s[-1] + 1 & 7)
    self:remove_trigger(event.l1_pressed)
    self:remove_trigger(event.r1_pressed)
    self:spawn("loadbab", 1)
    s:wait(1)
end

-- Every 17 to 77 seconds she says something and does one of her two moves by herself.
function part.talk_now_and_then(self, s)
    while true do
        s:wait(500 + game.random(10) * 200)
        self.object_a = game.player
        -- 2: one of her usual lines. It comes from where the player is, so it is never soft.
        game.play_babe_voice(2, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        if game.random(10) >= 5 then
            self:set_anim(2)
        else
            self:set_anim(1)
        end
        self:wait_anim_finished()
        self:set_anim(0)
    end
end

-- "X TO BUMP": animation 1 once. A dance that is under way (also a script "idle") is given up.
function part.on_cross_pressed(self, s)
    self:stop_script("idle")
    s:set_script_name("idle")
    s:wait(1)
    if self.shot_code ~= 0 then
        game.play_babe_comment(2)
    end
    self:set_anim(1)
    self:wait_anim_finished()
    self:set_anim(0)
end

-- Circle, "TO GRIND": the same with animation 2.
function part.on_circle_pressed(self, s)
    self:stop_script("idle")
    s:set_script_name("idle")
    s:wait(1)
    if self.shot_code ~= 0 then
        game.play_babe_comment(2)
    end
    self:set_anim(2)
    self:wait_anim_finished()
    self:set_anim(0)
end

-- Holds her on her place, whatever the animation does, and turns her. z would glide to script_int_b by a third of the
-- way in each frame, but nothing ever moves that goal.
function part.turn_on_her_place(self, s)
    while true do
        self.pos_z = self.pos_z + idiv(i32(self.script_int_b - self.pos_z), 3)
        self.rot_y = self.rot_y + self.script_int_a
        self.pos_x = self.script_int_d
        self.pos_y = 450
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        s:wait(1)
    end
end

-- Left and right change the turn between -32, 0 and 32 (about 3 degrees a frame): the other direction stops it first.
function part.on_left_pressed(self, s)
    self.script_int_a = self.script_int_a + 32
    if self.script_int_a > 32 then
        self.script_int_a = 32
    end
end

function part.on_right_pressed(self, s)
    self.script_int_a = self.script_int_a - 32
    if self.script_int_a < -32 then
        self.script_int_a = -32
    end
end
