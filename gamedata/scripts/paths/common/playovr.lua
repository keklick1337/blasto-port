-- Script playovr (OBJ) of the item COMMON in PATHS.
-- A subroutine that runs on the player: loads one of his sets of animations and starts an animation of it.
-- Arguments: s[-4] the set (0 basic, 4 cut scenes, 10 idling, 13 dying), s[-3] its number, which is also the animation
-- that is started, s[-2] the animation to play instead when the set cannot be loaded, -1 = start none in either case.
-- Result, also in s[-1]: 1 the set is in use, -1 nobody asked for it, -2 its place is locked.
script("playovr", "OBJ", function(self, s)
    local player = s.subject
    local load_result
    s:reserve(4)
    -- Any number that is no result.
    s[-1] = 777
    game.select_player_anim_set(s[-4], s[-3])
    load_result = s.subject:wait_use_anim_set(s[-4], s[-3])
    player = s.subject
    s[-1] = load_result
    -- Event 30 tells the result to other scripts of the player.
    player:raise_event(event.deflected, s[-1])
    -- Set 4 is started and locked by whoever asked for it.
    if s[-4] ~= 4 or s[-1] < 1 then
        if s[-1] == 1 then
            if -1 < s[-2] then
                player:restart_anim(s[-3])
            end
            game.lock_player_anim_set(s[-4])
        elseif s[-1] == -1 then
            -- In the original one case ran on into the next. Here s[-1] is -1 all the time, so the only thing that
            -- happens is the other animation, when there is one; a locked place (-2) never gets here.
            game.debug_print("anim load", " fail - ERROR", s[-4], s[-3])
            if -1 >= s[-2] then
                if s[-1] ~= -2 then
                    game.debug_print("anim load", " fail - LOCKED", s[-4], s[-3])
                    if -1 >= s[-2] then
                        if s[-1] ~= 0 then
                            game.debug_print("anim load", " NOT FINISHED", s[-4], s[-3])
                            if -1 < s[-2] then
                                player:restart_anim(s[-2])
                            end
                        else
                            game.debug_print("anim load", " NOT FINISHED", s[-4], s[-3])
                            if -1 < s[-2] then
                                player:restart_anim(s[-2])
                            end
                        end
                    else
                        player:restart_anim(s[-2])
                    end
                else
                    game.debug_print("anim load", " fail - LOCKED", s[-4], s[-3])
                    if -1 >= s[-2] then
                        if s[-1] ~= 0 then
                            game.debug_print("anim load", " NOT FINISHED", s[-4], s[-3])
                            if -1 < s[-2] then
                                player:restart_anim(s[-2])
                            end
                        else
                            game.debug_print("anim load", " NOT FINISHED", s[-4], s[-3])
                            if -1 < s[-2] then
                                player:restart_anim(s[-2])
                            end
                        end
                    else
                        player:restart_anim(s[-2])
                    end
                end
            else
                player:restart_anim(s[-2])
            end
        end
    end
    return s:ret(s[-1])
end)
