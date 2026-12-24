-- Script makepis (GLOBAL) of the item COMMON in DYLAN.
-- Shows the picture of the episode at the beginning of a level. The game starts it.
script("makepis", "GLOBAL", function(self, s)
    -- s[-1]: number of the level + 1, the lower 6 bits of title_state
    s:reserve(1)
    s[-1] = self.title_state & 63
    game.set_next_load_priority(10000)
    self:on_event(part.on_model_loaded, event.model_loaded)
    -- The number is put behind the name: EPSD01, EPSD13 ...
    if s[-1] >= 10 then
        self:request_model("EPSD", 1, s[-1])
    else
        self:request_model("EPSD0", 1, s[-1])
    end
end)

-- The picture is loaded: the script EPISODE shows it, 300 in front of the camera. s[-1]: as above.
function part.on_model_loaded(self, s)
    s:reserve(1)
    s[-1] = self.title_state & 63
    if s[-1] >= 10 then
        local picture_number = s[-1]
        local player = s:with(self.player)
        local picture = player:spawn_actor("EPSD", "EPISODE", picture_number)
        local _ = s:end_with()
        self.script_object = picture
    else
        local picture_number = s[-1]
        local player = s:with(self.player)
        local picture = player:spawn_actor("EPSD0", "EPISODE", picture_number)
        local _ = s:end_with()
        self.script_object = picture
    end
    self.script_object.pos_z = 300
end
