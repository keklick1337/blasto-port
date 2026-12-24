-- Script showLaz (GLOBAL) of the item COMMON in MATT.
-- Shows on the display for 3 seconds what the pistol has got. s[-2]: 1 = its new level, 666 = the laser upgrade.
-- s[-1]: frames left.
script("showLaz", "GLOBAL", function(self, s)
    s:reserve(2)
    -- Finds nothing: the script calls itself "showLas", not "showLaz". Two of them can run at once.
    self:stop_script("showLaz")
    s:set_script_name("showLas")
    s[-1] = 90
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        self:draw_weapon_banner(s[-2], s[-1])
        s:wait(1)
    end
end)
