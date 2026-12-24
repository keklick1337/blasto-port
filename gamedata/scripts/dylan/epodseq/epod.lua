-- Script Epod (OBJ) of the item EPODSEQ in DYLAN.
-- The capsule at the end of SP3TOSWP that takes Blasto from the space port to the desert. The scene begins when he
-- stands still on it for a moment and DESERT1 is loaded; then "EPDCAM" goes on.
-- script_short_a: 1 = he still stood on it at the second look.
script("Epod", "OBJ", function(self, s)
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:set_sense_flags(131072) -- 0x20000: stays when the player is far away
    self:on_event(part.on_too_far, event.too_far)
end)

function part.on_too_far(self, s)
    self:remove_self()
end

-- Something landed or stands on the capsule. s[-1]: who.
function part.on_touched_ground(self, s)
    local not_the_player, player_busy
    s:reserve(1)
    not_the_player = game.player ~= s[-1]
    player_busy = game.is_player_firing() == 0 -- gives 1 when he stands idle, whatever its name says
    if not_the_player or player_busy then
        self:on_event(part.on_touched_ground, event.touched_ground)
        return
    end
    -- Hold him, and look again: only who is still on it after some frames takes off.
    game.controls_locked = 1
    s:wait(5)
    self.script_short_a = 0
    self:on_event(part.on_still_standing, event.touched_ground)
    s:wait(5)
    if self.script_short_a == 0 then
        game.controls_locked = 0
        self:on_event(part.on_touched_ground, event.touched_ground)
        return
    end
    -- Two actors of DESERT1: when both are there, the next level is loaded.
    while true do
        s:wait(1)
        if game.find_actor_by_model("MATRULE") ~= 0 then
            if game.find_actor_by_model("EPODX") ~= 0 then
                break
            end
        end
    end
    self:spawn_actor("", "EPDCAM")
end

-- The second look: notes in script_short_a that it is the idle player again. s[-1]: who touched.
function part.on_still_standing(self, s)
    local not_the_player, player_busy
    s:reserve(1)
    not_the_player = game.player ~= s[-1]
    player_busy = game.is_player_firing() == 0
    if not not_the_player and not player_busy then
        self.script_short_a = 1
        return
    end
    self:on_event(part.on_still_standing, event.touched_ground)
end
