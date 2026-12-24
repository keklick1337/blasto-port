-- Script FINDOOR (OBJ) of the item COMMON in PATHS.
-- The two doors in Bosc's hall (FORT5). In a cut scene the door is actor 4; the camera script of the scene opens it.
script("FINDOOR", "OBJ", function(self, s)
    game.debug_print("BOSCDOOR", " start")
    game.set_cutscene_actor(4, self:get_self())
    self:on_event(part.open_door, event.deflected)
end)

-- Sent by the scene: moves 300 along z in a second, then up 3000 in two seconds, and stays open.
-- script_short_a: ticks left.
function part.open_door(self, s)
    s:reserve(1)
    game.debug_print("open bosc door")
    self.script_short_a = 30
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_z = self.pos_z + 10
        s:wait(1)
    end
    self.script_short_a = 60
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_y = self.pos_y - 50 -- y grows downwards
        s:wait(1)
    end
end
