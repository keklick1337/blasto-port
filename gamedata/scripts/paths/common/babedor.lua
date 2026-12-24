-- Script BABEDOR (OBJ) of the item COMMON in PATHS.
-- The door of the babes in FORT1. It stays shut until all 35 babes are saved; then Blasto's coming starts a scene
-- (cut scene 5) that leaves him without clothes, and the game gets its other ending.
-- The camera script of the scene knows the door as actor 7 and opens and shuts it by events.
script("BABEDOR", "OBJ", function(self, s)
    local player_y
    if game.cheats_enabled == 0 then
        if game.blasto_nude ~= 0 then
            return -- the scene was there already
        end
        -- Counts the saved babes. script_short_a: number of the babe, script_short_b: how many are saved.
        self.script_short_a = 0
        self.script_short_b = 0
        while true do
            local more_babes = b2i(self.script_short_a < 64)
            self.script_short_a = self.script_short_a + 1
            if more_babes == 0 then
                break
            end
            if game.get_babe_saved(self.script_short_a) ~= 0 then
                self.script_short_b = self.script_short_b + 1
            end
        end
        game.debug_print("num babes", self.script_short_b)
        if self.script_short_b < 35 then
            return
        end
    end
    self:on_event(part.open_door, event.deflected)
    self:on_event(part.shut_door, event.script_31)
    self:on_event(part.undress_blasto, event.jetpack_refueled)
    self:on_event(part.end_scene, event.script_33)
    s:wait(1)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("BLASNU2", 0)
    player_y = game.get_player_y()
    game.debug_print("babedor", " start", self.pos_y, self.height, player_y, self.player_distance_squared)
    self.object_a = game.player
    -- Until he is nearer than 5500 and stands on the ground.
    while 30250000 < self.player_distance_squared or self.object_a.ground_triangle == 0 do
        s:wait(5)
    end
    self:set_sense_flags(131072) -- is not removed when far away
    player_y = game.get_player_y()
    game.debug_print("babedor", " start2", self.pos_y, self.bottom_offset, player_y, self.player_distance_squared)
    game.controls_locked = 1
    -- script_short_d: 1 = the model of the naked Blasto is loaded.
    while self.script_short_d == 0 do
        s:wait(1)
    end
    game.set_flag_800100ac() -- the gallery of the babes in the menu is open from now on
    self:spawn_sibling(at("CANSTRT"), 5, 7, 0)
end)

-- The scene is over: the door may be removed again when he is far away.
function part.end_scene(self, s)
    self:clear_sense_flags(131072)
end

-- The model of the naked Blasto is there. object_c: an invisible actor that keeps it loaded.
function part.on_model_loaded(self, s)
    self.object_c = self:spawn_attached_actor("BLASNU2", "hide", 49)
    self.object_c.hidden = 1
    self.script_short_d = 1
    game.debug_print("got file", "blastnud", self.object_c)
end

-- Sent by the scene: turns the door open, 900 of 4096 steps of a full turn (79 degrees).
function part.open_door(self, s)
    if self.rot_y ~= 0 then
        return
    end
    while -900 < self.rot_y do
        self.rot_y = self.rot_y - 50
        s:wait(1)
    end
    self.rot_y = 3196 -- the same as -900
end

-- Sent by the scene: turns the open door shut.
function part.shut_door(self, s)
    if self.rot_y ~= 3196 then
        return
    end
    while self.rot_y < 4046 do
        self.rot_y = self.rot_y + 50
        s:wait(1)
    end
    self.rot_y = 0
end

-- Sent by the scene: Blasto gets the other model. Waits up to 600 ticks for it to be loaded.
-- script_short_c: how often it still looks.
function part.undress_blasto(self, s)
    local keep_waiting, player, keeper, previous_object_a, has_other_skin
    self.script_short_c = 300
    while true do
        keep_waiting = b2i(self.script_short_c ~= 0 and self.script_short_d == 0)
        self.script_short_c = self.script_short_c - 1
        if keep_waiting == 0 then
            break
        end
        s:wait(2)
    end
    if self.script_short_d == 0 then
        game.debug_print("blasto NUDE ", "error!")
        return
    end
    previous_object_a = self.object_a
    self.object_a = game.player
    has_other_skin = self.object_a.skin_model ~= 0
    s:hold(previous_object_a)
    if not has_other_skin then
        player = s:with(self.object_a)
        player:set_skin_model("BLASNU2")
        player = s:end_with()
    end
    game.blasto_nude = 1 -- also chooses the ending
    if self.object_c ~= 0 then
        keeper = s:with(self.object_c)
        keeper:remove_self()
        keeper = s:end_with()
    end
    self.object_a = s:take()
end
