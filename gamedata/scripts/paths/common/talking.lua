-- Script talking (OBJ) of the item COMMON in PATHS.
-- Blasto wags his head while he speaks. TESTPAT sets it on the event speech_state of the player.
script("talking", "OBJ", function(self, s)
    -- s[-1]: 20 when a line begins, 0 when it ends.
    s:reserve(1)
    if s[-1] == 0 then
        self.look_rot_z = 20
        s:wait(3)
        self.look_rot_z = 0
        self:stop_script("talking")
    else
        s:push(s[-1])
        s:call(part.talking, 1)
    end
end)

-- Rolls the head from side to side, a little less each time, and begins again. s[-3]: how many times at most.
function part.talking(self, s)
    -- s[-2]: rounds still to go. s[-1]: the look bone of before.
    s:reserve(3)
    self:stop_script("talking")
    s:set_script_name("talking")
    s:wait(15)
    s[-2] = s[-3]
    s[-1] = self.look_bone
    -- Bone 19: the head.
    self.look_bone = 19
    -- Not always the same beginning. 4096 = a full turn, so 150 is about 13 degrees.
    if game.frame & 1 ~= 0 then
        self.look_rot_z = 150
    end
    s:wait(3)
    while true do
        local rounds_left = s[-2]
        s[-2] = s[-2] - 1
        if rounds_left == 0 then
            break
        end
        self.look_rot_z = -150
        s:wait(3)
        self.look_rot_z = 100
        s:wait(3)
        self.look_rot_z = -100
        s:wait(3)
        self.look_rot_z = 50
        s:wait(3)
        self.look_rot_z = -50
        s:wait(3)
    end
    -- Comes to rest.
    self.look_rot_z = 35
    s:wait(3)
    self.look_rot_z = -35
    s:wait(3)
    self.look_rot_z = 20
    s:wait(3)
    self.look_rot_z = 0
    -- Only a look bone of 0 is put back; any other stays the head.
    local had_no_look_bone = b2i(s[-1] == 0)
    if had_no_look_bone ~= 0 then
        self.look_bone = 0
        had_no_look_bone = 0
    end
    return s:ret(had_no_look_bone)
end
