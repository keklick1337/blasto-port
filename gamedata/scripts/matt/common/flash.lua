-- Script flash (OBJ) of the item COMMON in MATT.
-- The light of a shot falls on the one who fires, for one frame.
-- s[-3] to s[-1]: colour red, green, blue.
script("flash", "OBJ", function(self, s)
    s:reserve(3)
    -- The script "light", which fades slowly, has the same name: only one of the two works at a time.
    self:stop_script("light")
    s:set_script_name("light")
    self.light_dir_x = 23000
    self.light_dir_y = 5000
    self.light_dir_z = 10000
    self:set_light_color(s[-3], s[-2], s[-1])
    s:wait(1)
    -- Back to about the usual light (128 is neutral).
    self:set_light_color(100, 100, 100)
end)
