-- Script toposv (OBJ) of the item COMMON in PATHS.
-- A subroutine for flying enemies (toplayr): flies to a place by setting its speed, so that walls still stop it. Ends
-- when it is nearer than 200 or comes no nearer.
-- Arguments: s[-18], s[-17], s[-16] = x, y, z of the place, s[-15] = ticks the way should take. Result: 1.
script("toposv", "OBJ", function(self, s)
    -- s[-14]: ticks gone by, s[-13], s[-12], s[-11]: x, y, z of the start; both only written.
    -- s[-10], s[-9], s[-8]: the way that is left along x, y, z.
    -- s[-7], s[-6], s[-5]: the wanted speed. s[-4], s[-3], s[-2]: the present speed.
    -- s[-1]: the square of the distance.
    s:reserve(18)
    s[-13] = self.pos_x
    s[-12] = self.pos_y
    s[-11] = self.pos_z
    s[-14] = 0
    -- The wanted speed, at most 90 in a tick along each axis.
    s[-7] = idiv(i32(s[-18] - self.pos_x), s[-15])
    s[-6] = idiv(i32(s[-17] - self.pos_y), s[-15])
    s[-5] = idiv(i32(s[-16] - self.pos_z), s[-15])
    if s[-7] > 90 then
        s[-7] = 90
    end
    if s[-7] < -90 then
        s[-7] = -90
    end
    if s[-6] > 90 then
        s[-6] = 90
    end
    if s[-6] < -90 then
        s[-6] = -90
    end
    if s[-5] > 90 then
        s[-5] = 90
    end
    if s[-5] < -90 then
        s[-5] = -90
    end
    -- The present speed begins with 1 in the right direction.
    s[-4] = sign(s[-7])
    s[-3] = sign(s[-6])
    s[-2] = sign(s[-5])
    s[-10] = s[-18] - self.pos_x
    s[-9] = s[-17] - self.pos_y
    s[-8] = s[-16] - self.pos_z
    while true do
        local distance_squared = i32(i32(s[-10] * s[-10]) + (i32(s[-9] * s[-9]) + i32(s[-8] * s[-8])))
        s[-1] = distance_squared
        -- 200 squared.
        if 40000 > distance_squared then
            break
        end
        -- For each axis, first of each pair for negative speeds: meant to double the speed until it is the wanted one.
        -- But the inner test is the wrong way round, so the wanted speed is there in the first tick.
        if s[-4] > s[-7] then
            s[-4] = s[-4] * 2
            if s[-4] > s[-7] then
                s[-4] = s[-7]
            end
        end
        if s[-4] < s[-7] then
            s[-4] = s[-4] * 2
            if s[-4] < s[-7] then
                s[-4] = s[-7]
            end
        end
        if s[-3] > s[-6] then
            s[-3] = s[-3] * 2
            if s[-3] > s[-6] then
                s[-3] = s[-6]
            end
        end
        if s[-3] < s[-6] then
            s[-3] = s[-3] * 2
            if s[-3] < s[-6] then
                s[-3] = s[-6]
            end
        end
        if s[-2] > s[-5] then
            s[-2] = s[-2] * 2
            if s[-2] > s[-5] then
                s[-2] = s[-5]
            end
        end
        if s[-2] < s[-5] then
            s[-2] = s[-2] * 2
            if s[-2] < s[-5] then
                s[-2] = s[-5]
            end
        end
        self.vel_x = s[-4]
        self.vel_y = s[-3]
        self.vel_z = s[-2]
        s:wait(1)
        s[-10] = s[-18] - self.pos_x
        s[-9] = s[-17] - self.pos_y
        s[-8] = s[-16] - self.pos_z
        -- Farther away than before (past the place, or held up): a way of 0 ends the loop.
        if s[-1] < i32(i32(s[-10] * s[-10]) + (i32(s[-9] * s[-9]) + i32(s[-8] * s[-8]))) then
            s[-10] = 0
            s[-9] = 0
            s[-8] = 0
        end
        s[-14] = s[-14] + 1
    end
    return s:ret(1)
end)
