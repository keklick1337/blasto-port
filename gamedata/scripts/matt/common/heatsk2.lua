-- Script heatsk2 (OBJ) of the item COMMON in MATT.
-- The rocket of the heat seeker when it has two or three targets (started by heatskr): it rises for 5 frames, bursts,
-- and one small rocket flies to each target.
-- object_a, object_b, object_c: the targets. script_short_a: frames left. mount: the small rocket just made.
script("heatsk2", "OBJ", function(self, s)
    local _
    self.local_vel_z = 50
    self.script_short_a = 5
    while true do
        local frames_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if frames_left == 0 then
            break
        end
        -- Forgets targets that are gone meanwhile.
        if self.object_a ~= 0 then
            if self.object_a.being_removed ~= 0 then
                self.object_a = 0
            end
        end
        if self.object_b ~= 0 then
            if self.object_b.being_removed ~= 0 then
                self.object_b = 0
            end
        end
        if self.object_c ~= 0 then
            if self.object_c.being_removed ~= 0 then
                self.object_c = 0
            end
        end
        self.local_vel_y = self.local_vel_y - 55
        self:update_shot_trail()
        s:wait(1)
    end
    -- Sparks, light grey splinters and a bang.
    game.create_emitter(1, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 16, 22), 120, 120, 120)
    self:play_sound(game.get_enemy_sound_bank(), 9)
    -- Shot 29 is a small rocket with the script heatskr. It gets its target before that script looks for it.
    if self.object_a ~= 0 then
        self.mount = game.fire_shot(29, 0, 0, 0)
        self.mount.object_a = self.object_a
        self.mount.pos_x = self.pos_x
        self.mount.pos_y = self.pos_y
        self.mount.pos_z = self.pos_z
        self.mount.rot_y = self.rot_y
        local rocket = s:with(self.mount)
        rocket:spawn(part.play_launch_sound, 0)
        _ = s:end_with()
    end
    if self.object_b ~= 0 then
        self.mount = game.fire_shot(29, 0, 0, 0)
        self.mount.object_a = self.object_b
        self.mount.pos_x = self.pos_x
        self.mount.pos_y = self.pos_y
        self.mount.pos_z = self.pos_z
        self.mount.rot_y = self.rot_y
        local rocket = s:with(self.mount)
        rocket:spawn(part.play_launch_sound, 4)
        _ = s:end_with()
    end
    if self.object_c ~= 0 then
        self.mount = game.fire_shot(29, 0, 0, 0)
        self.mount.object_a = self.object_c
        self.mount.pos_x = self.pos_x
        self.mount.pos_y = self.pos_y
        self.mount.pos_z = self.pos_z
        self.mount.rot_y = self.rot_y
        local rocket = s:with(self.mount)
        rocket:spawn(part.play_launch_sound, 8)
        _ = s:end_with()
    end
    self:remove_self_with_respawn(-1)
end)

-- Runs on each small rocket. s[-1]: a delay, so that the sounds come one after the other.
function part.play_launch_sound(self, s)
    s:reserve(1)
    s:wait(s[-1])
    self:play_sound("bl01", 2)
end
