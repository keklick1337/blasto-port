-- Script brnblas (OBJ) of the item COMMON in MATT.
-- Blasto turns black, crumbles to the ground and is whole again after some seconds. Looks like an early form of
-- blashto, or a test of it: no script of the game starts it and it costs no life.
script("brnblas", "OBJ", function(self, s)
    s:reserve(1)
    -- Only once at a time.
    if self:signal_script("brnburn") ~= 0 then
        return
    end
    s:set_script_name("brnburn")
    game.controls_locked = 1
    self:freeze_pose()
    self:tint_model(20, 20, 20)
    s:wait(30)
    -- s[-1]: step of the crumbling, 75 frames of 8. The pieces fall to 250 below his position.
    s[-1] = 0
    while s[-1] < 600 do
        local step = i32(s[-1] + 8)
        s[-1] = step
        self:shatter_model(1, step, 250)
        s:wait(1)
    end
    s:wait(200)
    game.controls_locked = 0
    self:restore_model()
end)
