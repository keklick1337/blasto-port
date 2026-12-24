-- Script temp (OBJ) of the item COMMON in PATHS.
-- A test of the makers that nothing uses: plays the frames 0 to 30 of a model again and again and lets it move.
script("temp", "OBJ", function(self, s)
    self.move_speed = 256
    self:attach_shadow()
    while true do
        -- 256: one frame of the animation in each tick.
        self:play_anim_frames(0, 30, self.move_speed, 256)
        -- 3: stopped by walls (1) and floors (2).
        self:move_and_collide(3)
        s:wait(1)
    end
end)
