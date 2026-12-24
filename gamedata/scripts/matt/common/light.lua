-- Script light (OBJ) of the item COMMON in MATT.
-- Muzzle light: the figure that fires (the player or an enemy) is lit in the colour of the shot for a moment.
-- The weapons start it. s[-4], s[-3], s[-2]: red, green, blue. s[-1]: steps left at the end.
script("light", "OBJ", function(self, s)
    s:reserve(4)
    s[-1] = 3
    -- A newer light takes the place of an older one; the script flash uses the same name.
    self:stop_script("light")
    s:set_script_name("light")
    self.light_dir_x = 23000
    self.light_dir_y = 5000
    self.light_dir_z = 10000
    self:set_light_color(s[-4], s[-3], s[-2])
    s:wait(5)
    -- Fades: three frames of blue that becomes stronger (155, 205, 255), then the usual grey.
    while true do
        local steps_left = s[-1]
        s[-1] = s[-1] - 1
        if steps_left == 0 then
            break
        end
        self:set_light_color(100, 100, 255 - 50 * s[-1])
        s:wait(1)
    end
    self:set_light_color(100, 100, 100)
end)
