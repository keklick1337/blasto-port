-- Script SPIDERS (OBJ) of the item SPIDERM in PATHS.
-- A small spider, laid by the large one (script SPIDERM, its creator). It runs after the player in a zigzag and blows
-- itself up beside him. creator.script_short_c counts the small spiders that are alive.
script("SPIDERS", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self.collision_mask = 4
    -- 0x1001B: sees the player (1), player near (2), floor below (8), turns to its target (0x10), runs its animation.
    self:replace_sense_flags(65563)
    self.gravity = 0
    -- 0x20000: stays when the player is far away.
    self:set_sense_flags(131072)
    self:turn_to_yaw(self.rot_y)
    self:on_event(part.on_too_far, event.too_far)
    self:on_event(part.explode, event.killed)
    self:on_event(at("hit"), event.hit)
    -- One and a half seconds as it was laid, then animation 2 before it starts to run.
    self:set_anim(1)
    s:wait(45)
    self:set_anim(2)
    self:wait_anim_finished()
    self:turn_to_player()
    self:spawn_sibling(part.chase_player)
end)

-- Nobody is near: gone, and one less for the large spider.
function part.on_too_far(self, s)
    if self.creator ~= 0 then
        self.creator.script_short_c = self.creator.script_short_c - 1
    end
    self:remove_self()
end

-- Killed, or close enough to the player: bone 11 swells to double its size within 10 frames, then it bursts.
-- s[-1]: frames so far.
function part.explode(self, s)
    s:reserve(1)
    self.scaled_bone = 11
    s[-1] = 0
    while true do
        local still_growing = b2i(s[-1] < 10)
        s[-1] = s[-1] + 1
        if still_growing == 0 then
            break
        end
        -- 4096 = 1.0.
        local bone_scale = i32(4096 + idiv(i32(4096 * s[-1]), 10))
        self.bone_scale_x = bone_scale
        self.bone_scale_y = bone_scale
        self.bone_scale_z = bone_scale
        s:wait(1)
    end
    self:spawn("death", 6)
    -- The result, which nobody uses: how many spiders there were, 0 without a creator.
    local spiders_before = self.creator
    if spiders_before ~= 0 then
        spiders_before = self.creator.script_short_c
        self.creator.script_short_c = self.creator.script_short_c - 1
    end
    return s:ret(spiders_before)
end

-- Runs to the player. s[-1]: changes between 0 and -1; at -1 it runs a little beside him.
-- script_short_a: 2 = it is running after him already.
function part.chase_player(self, s)
    s:reserve(1)
    s[-1] = 0
    if game.scripts_blocked ~= 0 then
        return
    end
    if self.script_short_a == 2 then
        return
    end
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    while true do
        self:turn_to_player()
        -- Nearer than 800 (squared: 640000).
        if 640000 >= self.player_distance_squared then
            self:turn_to_player()
            self:restart_anim(12)
            s:wait(2)
            s:call(part.explode)
        else
            local zigzag = ~s[-1]
            s[-1] = zigzag
            if zigzag ~= 0 then
                -- 300 of 4096, 26 degrees, to the left or to the right, or straight on.
                local player_x = game.get_player_x()
                local yaw_to_player = self:angle_from_point(player_x, game.get_player_z())
                self:turn_to_yaw(4095 & yaw_to_player + i32(i32(game.random(3) - 1) * 300))
            end
            -- Animation 16 runs; one time in four it stops for animation 11 instead.
            if game.random(4) ~= 2 then
                self:restart_anim(16)
                self:wait_anim_finished()
            else
                self:restart_anim(11)
                self:wait_anim_finished()
                s:wait(20)
            end
        end
    end
end
