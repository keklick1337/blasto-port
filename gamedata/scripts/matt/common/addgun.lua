-- Script addgun (OBJ) of the item COMMON in MATT.
-- Puts the usual pistol into Blasto's hand (or that of the evil Blasto in FORT1) and takes away what he held before.
-- It runs at the start, after death and when a special weapon is used up; getGun and powerup call it as a subroutine.
script("addgun", "OBJ", function(self, s)
    -- The one who gets the pistol. As a subroutine it may run on the object of a "with" of the caller.
    local holder = s.subject
    if holder.gun ~= 0 then
        local old_gun = s:with(holder.gun)
        old_gun:remove_self()
        holder = s:end_with()
    end
    holder.gun = 0
    -- The script "blasgun" fixes the model to the bone of the hand. 5133639 are the letters "GUN", without effect.
    local result = holder:spawn_attached_actor("GUN1", "blasgun", 5133639)
    holder.object_a = result
    if result ~= 0 then
        -- A quarter turn (4096 = full) and a small shift, so that it lies well in the hand.
        holder.object_a.rot_x = -1024
        holder.object_a.pos_y = 50
        holder.object_a.pos_z = 20
        result = 20
    end
    -- 0 when no gun could be made, else 20: only the last number that was used, nobody looks at it.
    return s:ret(result)
end)
