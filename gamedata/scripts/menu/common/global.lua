-- Script GLOBAL (GLOBAL) of the item COMMON in MENU.
-- The values with which the game begins: lives, light, picture and how the music follows the danger. self is the game.

-- Runs once at the start of the game and does not wait.
script("GLOBAL", "GLOBAL", function(self, s)
    self.lives = 5
    self.continues = 3
    -- What is drawn. The names debug_ and a number are switches of the makers whose purpose is unknown; the port does
    -- not read them, nor most of the other switches here.
    self.draw_models_enabled = 1
    self.draw_level_enabled = 1
    self.draw_static_models = 1
    self.debug_25c = 0
    self.shadows_enabled = 1
    -- The port does not read it either.
    self.model_clip_distance = 6000
    self.debug_1b0 = 1
    self.debug_1b4 = 1
    self.debug_1b8 = 1
    self.debug_250 = 1
    self.debug_1bc = 1
    self.debug_244 = 1
    self.debug_24c = 1
    self.debug_230 = 1
    self.water_wave_amplitude = 1
    self.debug_22c = 1
    self.draw_actors_flag = 1
    -- 0: the music follows the danger.
    self.sound_update_disabled = 0
    self.debug_1dc = 1
    -- Limits which parts of the level are drawn; what exactly is not certain.
    self.sky_param_a = 260
    self.sky_param_b = 0
    -- Danger for the music: enemies farther away than the first distance do not count, nearer than the second they make
    -- it wildest, and four of them are the greatest danger.
    self.danger_distance_max = 11500
    self.danger_distance_min = 1800
    self.danger_enemy_count = 4
    -- Three lights on the figures: colours red, green, blue. The port does not read the third one.
    self.light1_color_0 = 165
    self.light1_color_1 = 165
    self.light1_color_2 = 165
    self.light2_color_0 = 0
    self.light2_color_1 = 0
    self.light2_color_2 = 0
    self.light3_color_0 = 200
    self.light3_color_1 = 50
    self.light3_color_2 = 50
    -- Their directions; y grows downwards.
    self.light1_dir_x = 27000
    self.light1_dir_y = -5000
    self.light1_dir_z = 5000
    self.light2_dir_x = -27000
    self.light2_dir_y = -5000
    self.light2_dir_z = -5000
    self.light3_dir_x = -5000
    self.light3_dir_y = -5000
    self.light3_dir_z = 27000
    -- The picture is stretched along each axis, 4096 = 1.0: here 1.0, 0.6 and 0.75.
    self.view_scale_x = 4096
    self.view_scale_y = 2457
    self.view_scale_z = 3072
end)
