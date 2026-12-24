-- Script nuke (OBJ) of the item COMMON in MATT.
-- The nuke of the player (weapon 7) in flight: a rocket in an arc that explodes at the first thing it meets.
-- What the explosion does to the enemies is done by explode_shot; the picture is nukefx.
-- script_int_a: not 0 = the muzzle was inside of a wall. script_short_a: life time in frames.
script("nuke", "OBJ", function(self, s)
    self:attach_shadow()
    self.width = 200
    self.height = 200
    self.depth = 200
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 20
    -- Nose up at first; it sinks during the flight.
    self.rot_x = self.rot_x + 500
    -- 1.5 times the size of the model.
    self.scale_x = 6144
    self.scale_y = 6144
    self.scale_z = 6144
    self.no_object_collision = 1
    -- Fired into a wall: explodes at once.
    if self.script_int_a ~= 0 then
        return s:jump(part.on_hit)
    end
    self.script_short_a = 80
    self:spawn_sibling(part.vanish_after_flight)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_hit, event.touched_wall)
    self:on_event(part.on_hit, event.touched_ground)
    s:set_script_name("main")
    -- Walls, floors and the polygons of moving platforms.
    self.collision_mask = 131
    while true do
        -- Turns around its length and lowers the nose.
        self.rot_z = self.rot_z + 200
        self.rot_x = self.rot_x - 20
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- It met an actor, a wall or the floor.
function part.on_hit(self, s)
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.touched_ground)
    self:play_sound("amfx", 59)
    self:explode_shot()
    self:remove_self()
end

-- Beside the flight: a nuke that met nothing in its time goes away without an explosion.
function part.vanish_after_flight(self, s)
    s:wait(self.script_short_a)
    self:stop_script("main")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.touched_ground)
    self:remove_self()
end
