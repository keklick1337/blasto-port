-- Script byeboss (OBJ) of the item ZMAIN in PATHS.
-- The end of the swamp boss (script ZMAIN): green clouds, a flash, and his body flies to pieces.
-- s[-2]: the billboard of the flash. s[-1]: how far the pieces have flown.
script("byeboss", "OBJ", function(self, s)
    s:reserve(2)
    self:remove_trigger(event.killed)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("control")
    self:stop_script("hit")
    -- 0x10000: only runs his animation.
    self:replace_sense_flags(65536)
    self.collision_mask = self.collision_mask | 3
    s:wait(1)
    -- The noise comes from the player, so that it is loud everywhere.
    local kept_object = self.object_a
    self.object_a = game.player
    s:hold(kept_object)
    local player = s:with(self.object_a)
    player:spawn(part.rumble)
    player = s:end_with()
    self.object_a = s:take()
    self.damage = 0
    self:set_respawn_delay(-1)
    local own_x = self.pos_x
    local own_y = self.pos_y
    local own_z = self.pos_z
    -- 4 = green clouds, 800 to the sides, 1500 high.
    local game_object = s:with(game)
    game_object:spawn("bigMess", own_x, own_y, own_z, 800, 1500, 700, 4)
    game_object = s:end_with()
    -- 10 = plasma, blue-green.
    local flash = self:create_billboard(10, self.pos_x, self.pos_y, self.pos_z, 0)
    s[-2] = flash
    game.set_billboard_size(flash, 450)
    game.set_billboard_color(s[-2], 0, 200, 150)
    self:replace_sense_flags(0)
    self.floor_found = 0
    -- Has no effect: 0 follows before it is used.
    s[-1] = -400
    self:freeze_pose()
    s:wait(2)
    s[-1] = 0
    -- 50 frames; mode 0 scatters the pieces, 666666 means nothing in it.
    while s[-1] < 400 do
        local step = i32(s[-1] + 8)
        s[-1] = step
        self:shatter_model(0, step, 666666)
        s:wait(1)
    end
    self:remove_self()
end)

-- Runs on the player: seven noises by chance, 2 to 4 frames from one to the next. s[-1]: how many are left.
-- The banks of randSnd are letters as numbers: 2019978593 = "amfx", 825257058 = "bl01". Then follow the sound and how
-- much its pitch varies.
function part.rumble(self, s)
    s:reserve(1)
    s[-1] = 7
    self:play_sound(game.get_main_sound_bank(), 3)
    self:spawn("randSnd", 2019978593, 4, 2)
    while true do
        local noises_left = s[-1]
        s[-1] = s[-1] - 1
        if noises_left == 0 then
            break
        end
        local choice = game.random(2)
        if choice ~= 0 then
            if choice == 1 then
                self:spawn("randSnd", 825257058, 37, 20)
            end
        else
            self:spawn("randSnd", 2019978593, 23, 20)
        end
        s:wait(2 + game.random(3))
    end
end
