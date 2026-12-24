-- Script EPODROP (OBJ) of the item EPODSEQ in DYLAN.
-- The capsule leaves SP3TOSWP: it rises a little, stops with a jolt and falls out of sight. "EPDCAM" starts this on
-- the capsule and on its door, so that both move alike. At the end DESERT1 becomes visible.
-- script_short_a: counts frames, script_short_b: speed of the fall, object_a: the player,
-- s[-1]: the usual pitch of the sound of the fall.
script("EPODROP", "OBJ", function(self, s)
    s:reserve(1)
    self.object_a = game.player
    self.object_a.hidden = 1 -- he is inside
    self:remove_trigger(event.too_far)
    self:replace_sense_flags(131072) -- 0x20000: stays when the player is far away
    self:start_loop_sound(game.get_ambient_sound_bank(), 2, 2112) -- 2112: a name to stop it by
    s:wait(7)
    -- Up, 4 frames.
    self.script_short_a = 5
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        self.pos_y = self.pos_y - 400
        s:wait(1)
    end
    -- The jolt.
    s:wait(1)
    self.pos_y = self.pos_y + 50
    s:wait(1)
    self.pos_y = self.pos_y - 50
    self:stop_loop_sound(2112)
    game.load_level_sounds("DESERT1")
    s:wait(30)
    -- The fall, 49 frames: it begins with a hop up (-300) and grows faster until 1000 a frame.
    self.script_short_a = 50
    self.script_short_b = -300
    game.keep_levels_loaded = 1
    -- The sound is played three notes lower than usual, then goes back to its own pitch (-1).
    s[-1] = game.get_sound_pitch("amfx", 9, -1)
    game.slide_sound_pitch("amfx", 9, s[-1] - 3, 0, 2)
    game.play_sound_with_volume("amfx", 9, 80)
    game.slide_sound_pitch("amfx", 9, -1, 0, 2)
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        self.pos_y = self.pos_y + self.script_short_b
        if self.script_short_b < 1000 then
            self.script_short_b = self.script_short_b + 200
        end
        s:wait(1)
    end
    self.object_a = game.player
    game.level_to_unload = 47 -- SP3TOSWP
    game.set_level_visible("DESERT1", 1)
    game.keep_levels_loaded = 0
    self:remove_self()
end)
