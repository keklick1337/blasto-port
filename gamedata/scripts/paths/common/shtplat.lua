-- Script SHTPLAT (OBJ) of the item COMMON in PATHS.
-- A thing in FORT5 (model HITME) that is shot to pieces in a cut scene. It has place 10 of the scene, by which the
-- cues of the scene find it.
script("SHTPLAT", "OBJ", function(self, s)
    game.debug_print("SHTPLAT", " start")
    -- Kind 2048: a target for shots.
    self.collision_kind = 2048
    game.set_cutscene_actor(10, self:get_self())
    self:on_event(part.on_deflected, event.deflected, 1)
end)

-- The scene (SCRCAMM) says that it is hit. s[-2]: argument of the event, only printed.
function part.on_deflected(self, s)
    -- s[-1]: how far the pieces have fallen.
    s:reserve(2)
    game.debug_print("been hit", s[-2])
    -- Only in a cut scene, when the player has no control.
    if game.controls_locked == 0 then
        return
    end
    game.debug_print("been hit2", s[-2])
    s[-1] = 0
    -- 50 ticks; mode 1: the pieces fall to the height of its feet.
    while s[-1] < 400 do
        local fall_step = i32(s[-1] + 8)
        s[-1] = fall_step
        self:shatter_model(1, fall_step, self.height)
        s:wait(1)
    end
    -- -1: gone for good.
    self:remove_self_with_respawn(-1)
end
