-- Script tdetect (OBJ) of the item COMMON in PATHS.
-- Lets a box (PSHCRAT, BOXFALL, BOXBOOM) fall and lie. While it lies it needs no collision and no gravity; about three
-- times a second it is let go for a moment, in case that the floor below it is gone.
script("tdetect", "OBJ", function(self, s)
    -- s[-1]: ticks in the air.
    s:reserve(1)
    s:set_script_name("tdetect")
    s[-1] = 0
    while true do
        -- Falls, with floors (2) and actors (4) in its way. script_short_a: 1 = falling, 2 = lying.
        self.collision_mask = 6
        self:set_gravity(12)
        self.script_short_a = 1
        -- Contact flag 1024: it stands on something.
        while self.contact_flags & 1024 == 0 do
            s:wait(1)
            s[-1] = s[-1] + 1
        end
        -- Sound 57: the thud, not after the short test.
        if s[-1] > 2 then
            self:play_sound(game.get_main_sound_bank(), 57)
        end
        s[-1] = 0
        self.script_short_a = 2
        self.pos_y = self.pos_y + self.gravity
        self.vel_y = 0
        self.collision_mask = 0
        self:set_gravity(0)
        s:wait(8)
    end
end)
