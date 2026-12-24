-- Script default (OBJ) of the item COMMON in PATHS.
-- Walks straight on for ever and plays all frames of the model one after the other. By its name what an actor did
-- without a script of its own; no level of the game uses it.
-- param_a: how many times the frames were played, 0 to 3. param_b: its height, which it keeps.
script("default", "OBJ", function(self, s)
    local last_frame
    self.move_speed = 256
    self:attach_shadow()
    self.param_a = 0
    s:set_script_name("DEFAULT")
    self.drag_x = 512 -- keeps 1 / 8 of its speed in a tick
    self.drag_y = 4096
    self.drag_z = 512
    self.gravity = 12
    while true do
        last_frame = self:get_last_anim_frame()
        if self:play_anim_frames(0, last_frame, self.move_speed, 256) == 3 then -- 3 = finished
            self.param_a = self.param_a + 1
        end
        self.param_b = self.pos_y
        self:move_and_collide(3) -- walls and floors
        self.pos_y = self.param_b
        if self.param_a == 4 then
            self.param_a = 0
        end
        s:wait(1)
    end
end)
