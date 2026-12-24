-- Script gamover (GLOBAL) of the item COMMON in DYLAN.
-- Shows the picture GAME OVER. The game starts it when the last continue is used up.
script("gamover", "GLOBAL", function(self, s)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("GAMOVR", 1)
end)

-- The picture is loaded: the script EPISODE shows it, 400 in front of the camera.
function part.on_model_loaded(self, s)
    local player = s:with(self.player)
    local picture = player:spawn_actor("GAMOVR", "EPISODE")
    local _ = s:end_with()
    self.script_object = picture
    self.script_object.pos_z = 400
end
