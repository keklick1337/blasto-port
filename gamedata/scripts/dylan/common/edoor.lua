-- Script EDOOR (OBJ) of the item COMMON in DYLAN.
-- The door of the escape pod (DOOR1 in SPORT3 and SP3TOSWP). The scene in the pod (EPDCAM) tells it to move.
script("EDOOR", "OBJ", function(self, s)
    self:on_event(part.on_deflected, event.deflected)
end)

-- Turns the door by 256 a tick (4096 = a full turn) until it is past -1300, then it bangs and jumps back a little.
function part.on_deflected(self, s)
    repeat
        self.rot_y = self.rot_y - 256
        s:wait(1)
    until -1300 >= self.rot_y
    game.play_sound_with_volume(game.get_main_sound_bank(), 18, 90)
    self.rot_y = self.rot_y + 128
    s:wait(1)
    self.rot_y = self.rot_y - 128
end
