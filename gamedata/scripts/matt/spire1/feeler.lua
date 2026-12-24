-- Script feeler (OBJ) of the item SPIRE1 in MATT.
-- An actor without a model that a saucer sends out while its ray holds Blasto. It flies from the saucer to him again
-- and again. When it runs into a wall there is something between the two, and the saucer switches the ray off.
-- script_int_b: 1 = it met a wall; the saucer looks at this.
script("feeler", "OBJ", function(self, s)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self.collision_mask = 1 -- only walls stop it
    self.width = 400
    self.depth = 400
    self:set_turn_divisor(1) -- turns to its target at once
    self:replace_sense_flags(131088) -- 0x20010: turns to its target, stays when the player is far away
    self:turn_to_player()
    self:spawn_sibling(part.end_with_saucer)
    s:wait(2)
    self.local_vel_z = 500
    while true do
        s:wait(2)
        -- On its way, until it is within 700 of the player. It also goes to his height.
        while 490000 < self.player_distance_squared do
            self.object_a = game.player
            self.pos_y = game.approach(self.pos_y, self.object_a.pos_y, 8)
            s:wait(1)
        end
        -- Back to the saucer for the next flight.
        self.pos_x = self.creator.pos_x
        self.pos_y = self.creator.pos_y
        self.pos_z = self.creator.pos_z
    end
end)

-- Waits until the saucer is being removed and goes away with it.
function part.end_with_saucer(self, s)
    -- As | comes before ==, this is ((no creator) | being_removed) == 0.
    while b2i(self.creator == 0) | self.creator.being_removed == 0 do
        s:wait(1)
    end
    s:stop_other_scripts()
    self:remove_all_triggers()
    self:remove_self()
end

-- It met a wall: tells the saucer and is gone a tick later.
function part.on_touched_wall(self, s)
    self.script_int_b = 1
    s:wait(1)
    self:remove_self()
end
