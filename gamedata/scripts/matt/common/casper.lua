-- Script casper (OBJ) of the item COMMON in MATT.
-- The invisibility of the player, from a pickup or a bonus switch: he is drawn dark and translucent, and enemies aim
-- past him. It lasts 1000 frames (33 seconds), then blinks for two seconds.
-- s[-1]: frames left. A signal to "casper" ends it early.
script("casper", "OBJ", function(self, s)
    s:reserve(1)
    -- It takes the place of an earlier one and of the shield.
    self:stop_script("casper")
    self:stop_script("godmode")
    self:stop_script("godShit")
    self:stop_script("newborn")
    game.invulnerable = 0
    s[-1] = 1000
    self:set_vertex_tint(1, 1, 20, 20, 20, 230)
    s:set_script_name("casper")
    s:wait(1)
    game.invisible = 1
    self.hidden = 0
    return s:jump(part.count_down)
end)

-- The time runs. The part begins anew after every frame.
function part.count_down(self, s)
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        if s:take_signal() == 0 then
            s:wait(1)
            return s:jump(part.count_down)
        end
        -- Signalled: visible at once.
        self:set_vertex_tint(0, 0, 20, 20, 20, 230)
        s:wait(1)
        self:set_vertex_tint(2, 0, 20, 20, 20, 230)
        game.invisible = 0
        return
    end
    -- The last 60 frames: translucent and solid by turns as a warning.
    s[-1] = 60
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        if s:take_signal() ~= 0 then
            break
        end
        self:set_vertex_tint(1, s[-1] & 1, 20, 20, 20, 230)
        s:wait(1)
    end
    self:set_vertex_tint(0, 0, 20, 20, 20, 230)
    s:wait(1)
    self:set_vertex_tint(2, 0, 20, 20, 20, 230)
    game.invisible = 0
end
