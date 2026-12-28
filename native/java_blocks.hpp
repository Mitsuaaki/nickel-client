// Java blocks in Bedrock terms, for Java schematics (Sponge, Litematica, structure files).
// Derived from the Java -> Bedrock block mapping of 1.26.70; read by JavaBlock (game_nbt.hpp).
#pragma once

namespace nbt {
// Blocks called otherwise in Bedrock: "java>bedrock", or "java[property=value]>bedrock" when one property picks another
// block ("!=": any other value). A conditional row comes after the plain one of the same block and wins over it.
inline constexpr const char* const kJavaNames[] = {
    "acacia_sign>acacia_standing_sign", "acacia_slab[type=double]>acacia_double_slab",
    "acacia_wall_hanging_sign>acacia_hanging_sign", "andesite_slab[type=double]>andesite_double_slab",
    "attached_melon_stem>melon_stem", "attached_pumpkin_stem>pumpkin_stem",
    "bamboo_mosaic_slab[type=double]>bamboo_mosaic_double_slab", "bamboo_sign>bamboo_standing_sign",
    "bamboo_slab[type=double]>bamboo_double_slab", "bamboo_wall_hanging_sign>bamboo_hanging_sign",
    "beetroots>beetroot", "big_dripleaf_stem>big_dripleaf", "birch_sign>birch_standing_sign",
    "birch_slab[type=double]>birch_double_slab", "birch_wall_hanging_sign>birch_hanging_sign",
    "black_banner>standing_banner", "black_bed>bed", "black_wall_banner>wall_banner",
    "blackstone_slab[type=double]>blackstone_double_slab", "blast_furnace[lit=true]>lit_blast_furnace",
    "blue_banner>standing_banner", "blue_bed>bed", "blue_wall_banner>wall_banner",
    "brick_slab[type=double]>brick_double_slab", "bricks>brick_block", "brown_banner>standing_banner",
    "brown_bed>bed", "brown_wall_banner>wall_banner", "cave_air>air",
    "cave_vines[berries=true]>cave_vines_head_with_berries", "cave_vines_plant>cave_vines_body_with_berries",
    "cave_vines_plant[berries=false]>cave_vines", "cherry_sign>cherry_standing_sign",
    "cherry_slab[type=double]>cherry_double_slab", "cherry_wall_hanging_sign>cherry_hanging_sign",
    "cinnabar_brick_slab[type=double]>cinnabar_brick_double_slab", "cinnabar_slab[type=double]>cinnabar_double_slab",
    "cobbled_deepslate_slab[type=double]>cobbled_deepslate_double_slab",
    "cobblestone_slab[type=double]>cobblestone_double_slab", "cobblestone_stairs>stone_stairs", "cobweb>web",
    "comparator>powered_comparator", "comparator[powered=false]>unpowered_comparator",
    "copper_wall_torch>copper_torch", "creeper_wall_head>creeper_head", "crimson_sign>crimson_standing_sign",
    "crimson_slab[type=double]>crimson_double_slab", "crimson_wall_hanging_sign>crimson_hanging_sign",
    "cut_copper_slab[type=double]>double_cut_copper_slab",
    "cut_red_sandstone_slab[type=double]>cut_red_sandstone_double_slab",
    "cut_sandstone_slab[type=double]>cut_sandstone_double_slab", "cyan_banner>standing_banner", "cyan_bed>bed",
    "cyan_wall_banner>wall_banner", "dark_oak_sign>darkoak_standing_sign",
    "dark_oak_slab[type=double]>dark_oak_double_slab", "dark_oak_wall_hanging_sign>dark_oak_hanging_sign",
    "dark_oak_wall_sign>darkoak_wall_sign", "dark_prismarine_slab[type=double]>dark_prismarine_double_slab",
    "daylight_detector[inverted=true]>daylight_detector_inverted", "dead_bush>deadbush",
    "deepslate_brick_slab[type=double]>deepslate_brick_double_slab",
    "deepslate_redstone_ore[lit=true]>lit_deepslate_redstone_ore",
    "deepslate_tile_slab[type=double]>deepslate_tile_double_slab", "diorite_slab[type=double]>diorite_double_slab",
    "dirt_path>grass_path", "dragon_wall_head>dragon_head",
    "end_stone_brick_slab[type=double]>end_stone_brick_double_slab", "end_stone_brick_stairs>end_brick_stairs",
    "end_stone_bricks>end_bricks", "exposed_cut_copper_slab[type=double]>exposed_double_cut_copper_slab",
    "flowering_azalea_leaves>azalea_leaves_flowered", "frogspawn>frog_spawn", "furnace[lit=true]>lit_furnace",
    "granite_slab[type=double]>granite_double_slab", "gray_banner>standing_banner", "gray_bed>bed",
    "gray_wall_banner>wall_banner", "green_banner>standing_banner", "green_bed>bed", "green_wall_banner>wall_banner",
    "jack_o_lantern>lit_pumpkin", "jungle_sign>jungle_standing_sign", "jungle_slab[type=double]>jungle_double_slab",
    "jungle_wall_hanging_sign>jungle_hanging_sign", "kelp_plant>kelp", "lava[level!=0]>flowing_lava",
    "lava_cauldron>cauldron", "light>light_block_0", "light[level=1]>light_block_1", "light[level=10]>light_block_10",
    "light[level=11]>light_block_11", "light[level=12]>light_block_12", "light[level=13]>light_block_13",
    "light[level=14]>light_block_14", "light[level=15]>light_block_15", "light[level=2]>light_block_2",
    "light[level=3]>light_block_3", "light[level=4]>light_block_4", "light[level=5]>light_block_5",
    "light[level=6]>light_block_6", "light[level=7]>light_block_7", "light[level=8]>light_block_8",
    "light[level=9]>light_block_9", "light_blue_banner>standing_banner", "light_blue_bed>bed",
    "light_blue_wall_banner>wall_banner", "light_gray_banner>standing_banner", "light_gray_bed>bed",
    "light_gray_glazed_terracotta>silver_glazed_terracotta", "light_gray_wall_banner>wall_banner",
    "lily_pad>waterlily", "lime_banner>standing_banner", "lime_bed>bed", "lime_wall_banner>wall_banner",
    "magenta_banner>standing_banner", "magenta_bed>bed", "magenta_wall_banner>wall_banner", "magma_block>magma",
    "mangrove_sign>mangrove_standing_sign", "mangrove_slab[type=double]>mangrove_double_slab",
    "mangrove_wall_hanging_sign>mangrove_hanging_sign", "melon>melon_block",
    "mossy_cobblestone_slab[type=double]>mossy_cobblestone_double_slab",
    "mossy_stone_brick_slab[type=double]>mossy_stone_brick_double_slab", "moving_piston>moving_block",
    "mud_brick_slab[type=double]>mud_brick_double_slab", "nether_brick_slab[type=double]>nether_brick_double_slab",
    "nether_bricks>nether_brick", "nether_portal>portal", "nether_quartz_ore>quartz_ore", "note_block>noteblock",
    "oak_button>wooden_button", "oak_door>wooden_door", "oak_fence_gate>fence_gate",
    "oak_pressure_plate>wooden_pressure_plate", "oak_sign>standing_sign", "oak_slab[type=double]>oak_double_slab",
    "oak_trapdoor>trapdoor", "oak_wall_hanging_sign>oak_hanging_sign", "oak_wall_sign>wall_sign",
    "orange_banner>standing_banner", "orange_bed>bed", "orange_wall_banner>wall_banner",
    "oxidized_cut_copper_slab[type=double]>oxidized_double_cut_copper_slab", "pale_oak_sign>pale_oak_standing_sign",
    "pale_oak_slab[type=double]>pale_oak_double_slab", "pale_oak_wall_hanging_sign>pale_oak_hanging_sign",
    "petrified_oak_slab[type=double]>petrified_oak_double_slab", "piglin_wall_head>piglin_head",
    "pink_banner>standing_banner", "pink_bed>bed", "pink_wall_banner>wall_banner", "piston_head>piston_arm_collision",
    "piston_head[type=sticky]>sticky_piston_arm_collision", "player_wall_head>player_head",
    "polished_andesite_slab[type=double]>polished_andesite_double_slab",
    "polished_blackstone_brick_slab[type=double]>polished_blackstone_brick_double_slab",
    "polished_blackstone_slab[type=double]>polished_blackstone_double_slab",
    "polished_cinnabar_slab[type=double]>polished_cinnabar_double_slab",
    "polished_deepslate_slab[type=double]>polished_deepslate_double_slab",
    "polished_diorite_slab[type=double]>polished_diorite_double_slab",
    "polished_granite_slab[type=double]>polished_granite_double_slab",
    "polished_sulfur_slab[type=double]>polished_sulfur_double_slab",
    "polished_tuff_slab[type=double]>polished_tuff_double_slab", "potted_acacia_sapling>flower_pot",
    "potted_allium>flower_pot", "potted_azalea_bush>flower_pot", "potted_azure_bluet>flower_pot",
    "potted_bamboo>flower_pot", "potted_birch_sapling>flower_pot", "potted_blue_orchid>flower_pot",
    "potted_brown_mushroom>flower_pot", "potted_cactus>flower_pot", "potted_cherry_sapling>flower_pot",
    "potted_closed_eyeblossom>flower_pot", "potted_cornflower>flower_pot", "potted_crimson_fungus>flower_pot",
    "potted_crimson_roots>flower_pot", "potted_dandelion>flower_pot", "potted_dark_oak_sapling>flower_pot",
    "potted_dead_bush>flower_pot", "potted_fern>flower_pot", "potted_flowering_azalea_bush>flower_pot",
    "potted_golden_dandelion>flower_pot", "potted_jungle_sapling>flower_pot", "potted_lily_of_the_valley>flower_pot",
    "potted_mangrove_propagule>flower_pot", "potted_oak_sapling>flower_pot", "potted_open_eyeblossom>flower_pot",
    "potted_orange_tulip>flower_pot", "potted_oxeye_daisy>flower_pot", "potted_pale_oak_sapling>flower_pot",
    "potted_pink_tulip>flower_pot", "potted_poppy>flower_pot", "potted_red_mushroom>flower_pot",
    "potted_red_tulip>flower_pot", "potted_spruce_sapling>flower_pot", "potted_torchflower>flower_pot",
    "potted_warped_fungus>flower_pot", "potted_warped_roots>flower_pot", "potted_white_tulip>flower_pot",
    "potted_wither_rose>flower_pot", "powder_snow_cauldron>cauldron", "powered_rail>golden_rail",
    "prismarine_brick_slab[type=double]>prismarine_brick_double_slab",
    "prismarine_brick_stairs>prismarine_bricks_stairs", "prismarine_slab[type=double]>prismarine_double_slab",
    "purple_banner>standing_banner", "purple_bed>bed", "purple_wall_banner>wall_banner",
    "purpur_slab[type=double]>purpur_double_slab", "quartz_slab[type=double]>quartz_double_slab",
    "red_banner>standing_banner", "red_bed>bed", "red_nether_brick_slab[type=double]>red_nether_brick_double_slab",
    "red_nether_bricks>red_nether_brick", "red_sandstone_slab[type=double]>red_sandstone_double_slab",
    "red_wall_banner>wall_banner", "redstone_lamp[lit=true]>lit_redstone_lamp",
    "redstone_ore[lit=true]>lit_redstone_ore", "redstone_torch[lit=false]>unlit_redstone_torch",
    "redstone_wall_torch>redstone_torch", "redstone_wall_torch[lit=false]>unlit_redstone_torch",
    "repeater>powered_repeater", "repeater[powered=false]>unpowered_repeater",
    "resin_brick_slab[type=double]>resin_brick_double_slab", "rooted_dirt>dirt_with_roots",
    "sandstone_slab[type=double]>sandstone_double_slab", "shulker_box>undyed_shulker_box",
    "skeleton_wall_skull>skeleton_skull", "slime_block>slime", "small_dripleaf>small_dripleaf_block",
    "smoker[lit=true]>lit_smoker", "smooth_quartz_slab[type=double]>smooth_quartz_double_slab",
    "smooth_red_sandstone_slab[type=double]>smooth_red_sandstone_double_slab",
    "smooth_sandstone_slab[type=double]>smooth_sandstone_double_slab",
    "smooth_stone_slab[type=double]>smooth_stone_double_slab", "snow>snow_layer", "snow_block>snow",
    "soul_wall_torch>soul_torch", "spawner>mob_spawner", "spruce_sign>spruce_standing_sign",
    "spruce_slab[type=double]>spruce_double_slab", "spruce_wall_hanging_sign>spruce_hanging_sign",
    "stone_brick_slab[type=double]>stone_brick_double_slab", "stone_slab>normal_stone_slab",
    "stone_slab[type=double]>normal_stone_double_slab", "stone_stairs>normal_stone_stairs",
    "stonecutter>stonecutter_block", "sugar_cane>reeds", "sulfur_brick_slab[type=double]>sulfur_brick_double_slab",
    "sulfur_slab[type=double]>sulfur_double_slab", "tall_seagrass>seagrass", "terracotta>hardened_clay",
    "test_block>unknown", "test_instance_block>unknown", "tripwire>trip_wire",
    "tuff_brick_slab[type=double]>tuff_brick_double_slab", "tuff_slab[type=double]>tuff_double_slab",
    "twisting_vines_plant>twisting_vines", "void_air>air", "wall_torch>torch", "warped_sign>warped_standing_sign",
    "warped_slab[type=double]>warped_double_slab", "warped_wall_hanging_sign>warped_hanging_sign",
    "water[level!=0]>flowing_water", "water_cauldron>cauldron", "waxed_copper_block>waxed_copper",
    "waxed_cut_copper_slab[type=double]>waxed_double_cut_copper_slab",
    "waxed_exposed_cut_copper_slab[type=double]>waxed_exposed_double_cut_copper_slab",
    "waxed_oxidized_cut_copper_slab[type=double]>waxed_oxidized_double_cut_copper_slab",
    "waxed_weathered_cut_copper_slab[type=double]>waxed_weathered_double_cut_copper_slab",
    "weathered_cut_copper_slab[type=double]>weathered_double_cut_copper_slab", "weeping_vines_plant>weeping_vines",
    "white_banner>standing_banner", "white_bed>bed", "white_wall_banner>wall_banner",
    "wither_skeleton_wall_skull>wither_skeleton_skull", "yellow_banner>standing_banner", "yellow_bed>bed",
    "yellow_wall_banner>wall_banner", "zombie_wall_head>zombie_head",
};

// How one Bedrock state follows from Java properties: "state:type|properties|values=state value;..." (type b: byte,
// i: int, s: text; no property: always that value).
inline constexpr const char* const kJavaRules[] = {
    "pillar_axis:s|axis|x=x;y=y;z=z", "age_bit:b|stage|0=0;1=1", "hanging:b|hanging|false=0;true=1",
    "propagule_stage:i|age|0=0;1=1;2=2;3=3;4=4",
    "liquid_depth:i|level|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;2=2;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "brushed_progress:i|dusted|0=0;1=1;2=2;3=3", "persistent_bit:b|persistent|false=0;true=1",
    "facing_direction:i|facing|down=0;east=5;north=2;south=3;up=1;west=4", "triggered_bit:b|triggered|false=0;true=1",
    "direction:i|facing|east=3;north=2;south=0;west=1", "head_piece_bit:b|part|foot=0;head=1",
    "occupied_bit:b|occupied|false=0;true=1", "rail_data_bit:b|powered|false=0;true=1",
    "rail_direction:i|shape|ascending_east=2;ascending_north=4;ascending_south=5;ascending_west=3;east_west=1;"
    "north_south=0", "facing_direction:i|facing|down=0;east=4;north=3;south=2;up=1;west=5",
    "sea_grass_type:s|half|lower=double_bot;upper=double_top", "explode_bit:b|unstable|false=0;true=1",
    "books_stored:i|slot_0_occupied,slot_1_occupied,slot_2_occupied,slot_3_occupied,slot_4_occupied,"
    "slot_5_occupied|false,false,false,false,false,false=0;false,false,false,false,false,true=32;false,false,"
    "false,false,true,false=16;false,false,false,false,true,true=48;false,false,false,true,false,false=8;false,"
    "false,false,true,false,true=40;false,false,false,true,true,false=24;false,false,false,true,true,true=56;"
    "false,false,true,false,false,false=4;false,false,true,false,false,true=36;false,false,true,false,true,"
    "false=20;false,false,true,false,true,true=52;false,false,true,true,false,false=12;false,false,true,true,"
    "false,true=44;false,false,true,true,true,false=28;false,false,true,true,true,true=60;false,true,false,"
    "false,false,false=2;false,true,false,false,false,true=34;false,true,false,false,true,false=18;false,true,"
    "false,false,true,true=50;false,true,false,true,false,false=10;false,true,false,true,false,true=42;false,"
    "true,false,true,true,false=26;false,true,false,true,true,true=58;false,true,true,false,false,false=6;"
    "false,true,true,false,false,true=38;false,true,true,false,true,false=22;false,true,true,false,true,"
    "true=54;false,true,true,true,false,false=14;false,true,true,true,false,true=46;false,true,true,true,true,"
    "false=30;false,true,true,true,true,true=62;true,false,false,false,false,false=1;true,false,false,false,"
    "false,true=33;true,false,false,false,true,false=17;true,false,false,false,true,true=49;true,false,false,"
    "true,false,false=9;true,false,false,true,false,true=41;true,false,false,true,true,false=25;true,false,"
    "false,true,true,true=57;true,false,true,false,false,false=5;true,false,true,false,false,true=37;true,"
    "false,true,false,true,false=21;true,false,true,false,true,true=53;true,false,true,true,false,false=13;"
    "true,false,true,true,false,true=45;true,false,true,true,true,false=29;true,false,true,true,true,true=61;"
    "true,true,false,false,false,false=3;true,true,false,false,false,true=35;true,true,false,false,true,"
    "false=19;true,true,false,false,true,true=51;true,true,false,true,false,false=11;true,true,false,true,"
    "false,true=43;true,true,false,true,true,false=27;true,true,false,true,true,true=59;true,true,true,false,"
    "false,false=7;true,true,true,false,false,true=39;true,true,true,false,true,false=23;true,true,true,false,"
    "true,true=55;true,true,true,true,false,false=15;true,true,true,true,false,true=47;true,true,true,true,"
    "true,false=31;true,true,true,true,true,true=63",
    "minecraft:cardinal_direction:s|facing|east=east;north=north;south=south;west=west",
    "powered_bit:b|powered|false=0;true=1", "powered_shelf_type:i|side_chain|center=2;left=3;right=1;unconnected=0",
    "torch_facing_direction:s||=top", "torch_facing_direction:s|facing|east=west;north=south;south=north;west=east",
    "age:i|age|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;2=2;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "creaking_heart_state:s|creaking_heart_state|awake=awake;dormant=dormant;uprooted=uprooted",
    "natural:b|natural|false=0;true=1", "upside_down_bit:b|half|bottom=0;top=1",
    "weirdo_direction:i|facing|east=0;north=3;south=2;west=1",
    "redstone_signal:i|power|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;2=2;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "growth:i|age|0=0;1=1;2=2;3=3;4=4;5=5;6=6;7=7", "moisturized_amount:i|moisture|0=0;1=1;2=2;3=3;4=4;5=5;6=6;7=7",
    "ground_sign_direction:i|rotation|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;2=2;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "door_hinge_bit:b|hinge|left=0;right=1",
    "minecraft:cardinal_direction:s|facing|east=south;north=east;south=west;west=north",
    "open_bit:b|open|false=0;true=1", "upper_block_bit:b|half|lower=0;upper=1",
    "facing_direction:i|facing|east=5;north=2;south=3;west=4",
    "rail_direction:i|shape|ascending_east=2;ascending_north=4;ascending_south=5;ascending_west=3;east_west=1;"
    "north_east=9;north_south=0;north_west=8;south_east=6;south_west=7", "attached_bit:b|attached|false=0;true=1",
    "facing_direction:i|rotation|0=3;1=2;10=2;11=2;12=5;13=2;14=2;15=2;2=2;3=2;4=4;5=2;6=2;7=2;8=2;9=2",
    "hanging:b||=1", "attached_bit:b||=1", "ground_sign_direction:i|facing|east=12;north=8;south=0;west=4",
    "lever_direction:s|face,facing|ceiling,east=down_east_west;ceiling,north=down_north_south;ceiling,"
    "south=down_north_south;ceiling,west=down_east_west;floor,east=up_east_west;floor,north=up_north_south;"
    "floor,south=up_north_south;floor,west=up_east_west;wall,east=east;wall,north=north;wall,south=south;wall,"
    "west=west",
    "open_bit:b|face,facing,powered|ceiling,east,false=1;ceiling,east,true=0;ceiling,north,false=0;ceiling,"
    "north,true=1;ceiling,south,false=1;ceiling,south,true=0;ceiling,west,false=0;ceiling,west,true=1;floor,"
    "east,false=1;floor,east,true=0;floor,north,false=0;floor,north,true=1;floor,south,false=1;floor,south,"
    "true=0;floor,west,false=0;floor,west,true=1;wall,east,false=0;wall,east,true=1;wall,north,false=0;wall,"
    "north,true=1;wall,south,false=0;wall,south,true=1;wall,west,false=0;wall,west,true=1",
    "redstone_signal:i|powered|false=0;true=15", "button_pressed_bit:b|powered|false=0;true=1",
    "facing_direction:i|face,facing|ceiling,east=0;ceiling,north=0;ceiling,south=0;ceiling,west=0;floor,east=1;"
    "floor,north=1;floor,south=1;floor,west=1;wall,east=5;wall,north=2;wall,south=3;wall,west=4",
    "height:i|layers|1=0;2=1;3=2;4=3;5=4;6=5;7=6;8=7", "portal_axis:s|axis|x=x;z=z",
    "bite_counter:i|bites|0=0;1=1;2=2;3=3;4=4;5=5;6=6", "repeater_delay:i|delay|1=0;2=1;3=2;4=3",
    "direction:i|facing|east=0;north=3;south=2;west=1",
    "huge_mushroom_bits:i|down,east,north,south,up,west|false,false,false,false,false,false=0;false,false,"
    "false,false,false,true=4;false,false,false,false,true,false=5;false,false,false,false,true,true=4;false,"
    "false,false,true,false,false=8;false,false,false,true,false,true=7;false,false,false,true,true,false=8;"
    "false,false,false,true,true,true=7;false,false,true,false,false,false=2;false,false,true,false,false,"
    "true=1;false,false,true,false,true,false=2;false,false,true,false,true,true=1;false,false,true,true,false,"
    "false=2;false,false,true,true,false,true=1;false,false,true,true,true,false=2;false,false,true,true,true,"
    "true=1;false,true,false,false,false,false=6;false,true,false,false,false,true=4;false,true,false,false,"
    "true,false=6;false,true,false,false,true,true=4;false,true,false,true,false,false=9;false,true,false,true,"
    "false,true=7;false,true,false,true,true,false=9;false,true,false,true,true,true=7;false,true,true,false,"
    "false,false=3;false,true,true,false,false,true=1;false,true,true,false,true,false=3;false,true,true,false,"
    "true,true=1;false,true,true,true,false,false=3;false,true,true,true,false,true=1;false,true,true,true,"
    "true,false=3;false,true,true,true,true,true=14;true,false,false,false,false,false=14;true,false,false,"
    "false,false,true=4;true,false,false,false,true,false=5;true,false,false,false,true,true=4;true,false,"
    "false,true,false,false=8;true,false,false,true,false,true=7;true,false,false,true,true,false=8;true,false,"
    "false,true,true,true=7;true,false,true,false,false,false=2;true,false,true,false,false,true=1;true,false,"
    "true,false,true,false=2;true,false,true,false,true,true=1;true,false,true,true,false,false=2;true,false,"
    "true,true,false,true=1;true,false,true,true,true,false=2;true,false,true,true,true,true=1;true,true,false,"
    "false,false,false=6;true,true,false,false,false,true=4;true,true,false,false,true,false=6;true,true,false,"
    "false,true,true=4;true,true,false,true,false,false=9;true,true,false,true,false,true=7;true,true,false,"
    "true,true,false=9;true,true,false,true,true,true=7;true,true,true,false,false,false=3;true,true,true,"
    "false,false,true=1;true,true,true,false,true,false=3;true,true,true,false,true,true=1;true,true,true,true,"
    "false,false=3;true,true,true,true,false,true=1;true,true,true,true,true,false=3;true,true,true,true,true,"
    "true=14",
    "huge_mushroom_bits:i|down,east,north,south,up,west|false,false,false,false,false,false=0;false,false,"
    "false,false,false,true=10;false,false,false,false,true,false=15;false,false,false,false,true,true=15;"
    "false,false,false,true,false,false=10;false,false,false,true,false,true=10;false,false,false,true,true,"
    "false=15;false,false,false,true,true,true=15;false,false,true,false,false,false=10;false,false,true,false,"
    "false,true=10;false,false,true,false,true,false=15;false,false,true,false,true,true=15;false,false,true,"
    "true,false,false=10;false,false,true,true,false,true=10;false,false,true,true,true,false=15;false,false,"
    "true,true,true,true=15;false,true,false,false,false,false=10;false,true,false,false,false,true=10;false,"
    "true,false,false,true,false=15;false,true,false,false,true,true=15;false,true,false,true,false,false=10;"
    "false,true,false,true,false,true=10;false,true,false,true,true,false=15;false,true,false,true,true,"
    "true=15;false,true,true,false,false,false=10;false,true,true,false,false,true=10;false,true,true,false,"
    "true,false=15;false,true,true,false,true,true=15;false,true,true,true,false,false=10;false,true,true,true,"
    "false,true=10;false,true,true,true,true,false=15;false,true,true,true,true,true=15;true,false,false,false,"
    "false,false=15;true,false,false,false,false,true=15;true,false,false,false,true,false=15;true,false,false,"
    "false,true,true=15;true,false,false,true,false,false=15;true,false,false,true,false,true=15;true,false,"
    "false,true,true,false=15;true,false,false,true,true,true=15;true,false,true,false,false,false=15;true,"
    "false,true,false,false,true=15;true,false,true,false,true,false=15;true,false,true,false,true,true=15;"
    "true,false,true,true,false,false=15;true,false,true,true,false,true=15;true,false,true,true,true,false=15;"
    "true,false,true,true,true,true=15;true,true,false,false,false,false=15;true,true,false,false,false,"
    "true=15;true,true,false,false,true,false=15;true,true,false,false,true,true=15;true,true,false,true,false,"
    "false=15;true,true,false,true,false,true=15;true,true,false,true,true,false=15;true,true,false,true,true,"
    "true=15;true,true,true,false,false,false=15;true,true,true,false,false,true=15;true,true,true,false,true,"
    "false=15;true,true,true,false,true,true=15;true,true,true,true,false,false=15;true,true,true,true,false,"
    "true=15;true,true,true,true,true,false=15;true,true,true,true,true,true=15",
    "minecraft:cardinal_direction:s||=north", "growth:i||=7",
    "vine_direction_bits:i|east,north,south,west|false,false,false,false=0;false,false,false,true=2;false,"
    "false,true,false=1;false,false,true,true=3;false,true,false,false=4;false,true,false,true=6;false,true,"
    "true,false=5;false,true,true,true=7;true,false,false,false=8;true,false,false,true=10;true,false,true,"
    "false=9;true,false,true,true=11;true,true,false,false=12;true,true,false,true=14;true,true,true,false=13;"
    "true,true,true,true=15",
    "multi_face_direction_bits:i|down,east,north,south,up,west|false,false,false,false,false,false=0;false,"
    "false,false,false,false,true=8;false,false,false,false,true,false=2;false,false,false,false,true,true=10;"
    "false,false,false,true,false,false=4;false,false,false,true,false,true=12;false,false,false,true,true,"
    "false=6;false,false,false,true,true,true=14;false,false,true,false,false,false=16;false,false,true,false,"
    "false,true=24;false,false,true,false,true,false=18;false,false,true,false,true,true=26;false,false,true,"
    "true,false,false=20;false,false,true,true,false,true=28;false,false,true,true,true,false=22;false,false,"
    "true,true,true,true=30;false,true,false,false,false,false=32;false,true,false,false,false,true=40;false,"
    "true,false,false,true,false=34;false,true,false,false,true,true=42;false,true,false,true,false,false=36;"
    "false,true,false,true,false,true=44;false,true,false,true,true,false=38;false,true,false,true,true,"
    "true=46;false,true,true,false,false,false=48;false,true,true,false,false,true=56;false,true,true,false,"
    "true,false=50;false,true,true,false,true,true=58;false,true,true,true,false,false=52;false,true,true,true,"
    "false,true=60;false,true,true,true,true,false=54;false,true,true,true,true,true=62;true,false,false,false,"
    "false,false=1;true,false,false,false,false,true=9;true,false,false,false,true,false=3;true,false,false,"
    "false,true,true=11;true,false,false,true,false,false=5;true,false,false,true,false,true=13;true,false,"
    "false,true,true,false=7;true,false,false,true,true,true=15;true,false,true,false,false,false=17;true,"
    "false,true,false,false,true=25;true,false,true,false,true,false=19;true,false,true,false,true,true=27;"
    "true,false,true,true,false,false=21;true,false,true,true,false,true=29;true,false,true,true,true,false=23;"
    "true,false,true,true,true,true=31;true,true,false,false,false,false=33;true,true,false,false,false,"
    "true=41;true,true,false,false,true,false=35;true,true,false,false,true,true=43;true,true,false,true,false,"
    "false=37;true,true,false,true,false,true=45;true,true,false,true,true,false=39;true,true,false,true,true,"
    "true=47;true,true,true,false,false,false=49;true,true,true,false,false,true=57;true,true,true,false,true,"
    "false=51;true,true,true,false,true,true=59;true,true,true,true,false,false=53;true,true,true,true,false,"
    "true=61;true,true,true,true,true,false=55;true,true,true,true,true,true=63",
    "in_wall_bit:b|in_wall|false=0;true=1", "minecraft:vertical_half:s|type|bottom=bottom;double=bottom;top=top",
    "wall_connection_type_east:s|east|low=short;none=none;tall=tall",
    "wall_connection_type_north:s|north|low=short;none=none;tall=tall",
    "wall_connection_type_south:s|south|low=short;none=none;tall=tall",
    "wall_connection_type_west:s|west|low=short;none=none;tall=tall", "wall_post_bit:b|up|false=0;true=1",
    "age:i|age|0=0;1=1;2=2;3=3", "brewing_stand_slot_a_bit:b|has_bottle_0|false=0;true=1",
    "brewing_stand_slot_b_bit:b|has_bottle_1|false=0;true=1",
    "brewing_stand_slot_c_bit:b|has_bottle_2|false=0;true=1", "fill_level:i|level|1=3;2=4;3=6",
    "cauldron_liquid:s||=lava", "fill_level:i||=6", "cauldron_liquid:s||=powder_snow",
    "end_portal_eye_bit:b|eye|false=0;true=1", "age:i|age|0=0;1=1;2=2", "disarmed_bit:b|disarmed|false=0;true=1",
    "suspended_bit:b||=1", "conditional_bit:b|conditional|false=0;true=1", "facing_direction:i||=1",
    "output_lit_bit:b|powered|false=0;true=1", "output_subtract_bit:b|mode|compare=0;subtract=1",
    "facing_direction:i|facing|down=0;east=5;north=2;south=3;west=4", "toggle_bit:b|enabled|false=0;true=1",
    "age:i|age|0=0;1=1;2=2;3=3;4=4;5=5", "growth:i|age|0=0;1=4", "growth:i|age|0=0;1=1;2=3;3=5;4=7",
    "growth:i|age|0=0;1=3;2=4;3=7",
    "minecraft:facing_direction:s|facing|down=down;east=east;north=north;south=south;up=up;west=west",
    "kelp_age:i|age|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;16=16;17=17;18=18;19=19;2=2;20=20;21=21;22=22;"
    "23=23;24=24;25=25;3=3;4=4;5=5;6=6;7=7;8=8;9=9", "cracked_state:s|hatch|0=no_cracks;1=cracked;2=max_cracked",
    "turtle_egg_count:s|eggs|1=one_egg;2=two_egg;3=three_egg;4=four_egg",
    "rehydration_level:i|hydration|0=0;1=1;2=2;3=3", "coral_direction:i|facing|east=1;north=2;south=3;west=0",
    "cluster_count:i|pickles|1=0;2=1;3=2;4=3", "dead_bit:b|waterlogged|false=1;true=0",
    "bamboo_leaf_size:s|leaves|large=large_leaves;none=no_leaves;small=small_leaves",
    "bamboo_stalk_thickness:s|age|0=thin;1=thick", "drag_down:b|drag|false=0;true=1",
    "stability:i|distance|0=0;1=1;2=2;3=3;4=4;5=5;6=6;7=7", "stability_check:b||=1",
    "attachment:s|face|ceiling=hanging;floor=standing;wall=side",
    "attachment:s|attachment|ceiling=hanging;double_wall=multiple;floor=standing;single_wall=side",
    "direction:i|facing|east=1;north=0;south=2;west=3", "toggle_bit:b|powered|false=0;true=1",
    "extinguished:b|lit|false=1;true=0", "growth:i|age|0=0;1=1;2=2;3=3",
    "weeping_vines_age:i|age|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;16=16;17=17;18=18;19=19;2=2;20=20;"
    "21=21;22=22;23=23;24=24;25=25;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "twisting_vines_age:i|age|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;16=16;17=17;18=18;19=19;2=2;20=20;"
    "21=21;22=22;23=23;24=24;25=25;3=3;4=4;5=5;6=6;7=7;8=8;9=9",
    "structure_block_type:s|mode|corner=corner;data=data;load=load;save=save",
    "facing_direction:i|orientation|down_east=0;down_north=0;down_south=0;down_west=0;east_up=5;north_up=2;"
    "south_up=3;up_east=1;up_north=1;up_south=1;up_west=1;west_up=4",
    "rotation:i|orientation|down_east=3;down_north=0;down_south=2;down_west=1;east_up=0;north_up=0;south_up=0;"
    "up_east=1;up_north=0;up_south=2;up_west=3;west_up=0",
    "composter_fill_level:i|level|0=0;1=1;2=2;3=3;4=4;5=5;6=6;7=7;8=8",
    "honey_level:i|honey_level|0=0;1=1;2=2;3=3;4=4;5=5", "respawn_anchor_charge:i|charges|0=0;1=1;2=2;3=3;4=4",
    "candles:i|candles|1=0;2=1;3=2;4=3", "lit:b|lit|false=0;true=1",
    "minecraft:block_face:s|facing|down=down;east=east;north=north;south=south;up=up;west=west",
    "potent_sulfur_state:s|potent_sulfur_state|continuous=continuous;dormant=dormant;dry=dry;erupting=erupting;"
    "wet=wet", "sculk_sensor_phase:i|sculk_sensor_phase|active=1;cooldown=2;inactive=0",
    "bloom:b|bloom|false=0;true=1", "active:b|shrieking|false=0;true=1", "can_summon:b|can_summon|false=0;true=1",
    "dripstone_thickness:s|thickness|base=base;frustum=frustum;middle=middle;tip=tip;tip_merge=merge",
    "hanging:b|vertical_direction|down=1;up=0",
    "growing_plant_age:i|age|0=0;1=1;10=10;11=11;12=12;13=13;14=14;15=15;16=16;17=17;18=18;19=19;2=2;20=20;"
    "21=21;22=22;23=23;24=24;25=25;3=3;4=4;5=5;6=6;7=7;8=8;9=9", "growth:i|flower_amount|1=0;2=1;3=2;4=3",
    "growth:i|segment_amount|1=0;2=1;3=2;4=3", "big_dripleaf_head:b||=1",
    "big_dripleaf_tilt:s|tilt|full=full_tilt;none=none;partial=partial_tilt;unstable=unstable",
    "minecraft:cardinal_direction:s|facing|east=north;north=west;south=east;west=south",
    "crafting:b|crafting|false=0;true=1",
    "orientation:s|orientation|down_east=down_east;down_north=down_north;down_south=down_south;"
    "down_west=down_west;east_up=east_up;north_up=north_up;south_up=south_up;up_east=up_east;up_north=up_north;"
    "up_south=up_south;up_west=up_west;west_up=west_up", "ominous:b|ominous|false=0;true=1",
    "trial_spawner_state:i|trial_spawner_state|active=2;cooldown=5;ejecting_reward=4;inactive=0;"
    "waiting_for_players=1;waiting_for_reward_ejection=3",
    "vault_state:s|vault_state|active=active;ejecting=ejecting;inactive=inactive;unlocking=unlocking",
    "pale_moss_carpet_side_east:s|east|low=short;none=none;tall=tall",
    "pale_moss_carpet_side_north:s|north|low=short;none=none;tall=tall",
    "pale_moss_carpet_side_south:s|south|low=short;none=none;tall=tall",
    "pale_moss_carpet_side_west:s|west|low=short;none=none;tall=tall", "upper_block_bit:b|bottom|false=1;true=0",
    "tip:b|tip|false=0;true=1", "minecraft:connection_east:b|east|false=0;true=1",
    "minecraft:connection_north:b|north|false=0;true=1", "minecraft:connection_south:b|south|false=0;true=1",
    "minecraft:connection_up:b|up|false=0;true=1", "minecraft:connection_west:b|west|false=0;true=1",
    "minecraft:corner:s|shape|inner_left=inner_left;inner_right=inner_right;outer_left=outer_left;"
    "outer_right=outer_right;straight=none", "redstone_east:s|east|none=none;side=side;up=up",
    "redstone_north:s|north|none=none;side=side;up=up", "redstone_south:s|south|none=none;side=side;up=up",
    "redstone_west:s|west|none=none;side=side;up=up", "locked:b|locked|false=0;true=1",
    "minecraft:connection_down:b|down|false=0;true=1", "bottom:b|bottom|false=0;true=1",
};

// Rows of kJavaRules, then the Java blocks they apply to (a block can be in two rows). States that are missing here keep their first value.
inline constexpr const char* const kJavaBlocks[] = {
    "0|pale_oak_wood,oak_log,spruce_log,birch_log,jungle_log,acacia_log,cherry_log,dark_oak_log,pale_oak_log,"
    "mangrove_log,muddy_mangrove_roots,bamboo_block,stripped_spruce_log,stripped_birch_log,stripped_jungle_log,"
    "stripped_acacia_log,stripped_cherry_log,stripped_dark_oak_log,stripped_pale_oak_log,stripped_oak_log,"
    "stripped_mangrove_log,stripped_bamboo_block,oak_wood,spruce_wood,birch_wood,jungle_wood,acacia_wood,"
    "cherry_wood,dark_oak_wood,mangrove_wood,stripped_oak_wood,stripped_spruce_wood,stripped_birch_wood,"
    "stripped_jungle_wood,stripped_acacia_wood,stripped_cherry_wood,stripped_dark_oak_wood,"
    "stripped_pale_oak_wood,stripped_mangrove_wood,basalt,polished_basalt,iron_chain,copper_chain,"
    "exposed_copper_chain,weathered_copper_chain,oxidized_copper_chain,waxed_copper_chain,"
    "waxed_exposed_copper_chain,waxed_weathered_copper_chain,waxed_oxidized_copper_chain,quartz_pillar,"
    "hay_block,purpur_pillar,bone_block,warped_stem,stripped_warped_stem,warped_hyphae,stripped_warped_hyphae,"
    "crimson_stem,stripped_crimson_stem,crimson_hyphae,stripped_crimson_hyphae,deepslate,infested_deepslate,"
    "ochre_froglight,verdant_froglight,pearlescent_froglight",
    "1|oak_sapling,spruce_sapling,birch_sapling,jungle_sapling,acacia_sapling,cherry_sapling,dark_oak_sapling,"
    "pale_oak_sapling", "2,3|mangrove_propagule", "4|water,lava", "5|suspicious_sand,suspicious_gravel",
    "6|oak_leaves,spruce_leaves,birch_leaves,jungle_leaves,acacia_leaves,cherry_leaves,dark_oak_leaves,"
    "pale_oak_leaves,mangrove_leaves,azalea_leaves,flowering_azalea_leaves", "7,8|dispenser,dropper",
    "9,10,11|white_bed,orange_bed,magenta_bed,light_blue_bed,yellow_bed,lime_bed,pink_bed,gray_bed,"
    "light_gray_bed,cyan_bed,purple_bed,blue_bed,brown_bed,green_bed,red_bed,black_bed",
    "12,13|powered_rail,detector_rail,activator_rail", "14|sticky_piston,piston,piston_head,end_rod",
    "15|tall_seagrass", "16|tnt", "17,9|chiseled_bookshelf",
    "18,19,20|acacia_shelf,bamboo_shelf,birch_shelf,cherry_shelf,crimson_shelf,dark_oak_shelf,jungle_shelf,"
    "mangrove_shelf,oak_shelf,pale_oak_shelf,spruce_shelf,warped_shelf",
    "21|torch,redstone_torch,soul_torch,copper_torch",
    "22|wall_torch,redstone_wall_torch,soul_wall_torch,copper_wall_torch", "23|fire,cactus,sugar_cane",
    "24,25,0|creaking_heart",
    "26,27|oak_stairs,cobblestone_stairs,brick_stairs,stone_brick_stairs,mud_brick_stairs,resin_brick_stairs,"
    "nether_brick_stairs,sandstone_stairs,spruce_stairs,birch_stairs,jungle_stairs,quartz_stairs,acacia_stairs,"
    "cherry_stairs,dark_oak_stairs,pale_oak_stairs,mangrove_stairs,bamboo_stairs,bamboo_mosaic_stairs,"
    "prismarine_stairs,prismarine_brick_stairs,dark_prismarine_stairs,red_sandstone_stairs,purpur_stairs,"
    "polished_granite_stairs,smooth_red_sandstone_stairs,mossy_stone_brick_stairs,polished_diorite_stairs,"
    "mossy_cobblestone_stairs,end_stone_brick_stairs,stone_stairs,smooth_sandstone_stairs,smooth_quartz_stairs,"
    "granite_stairs,andesite_stairs,red_nether_brick_stairs,polished_andesite_stairs,diorite_stairs,"
    "crimson_stairs,warped_stairs,blackstone_stairs,polished_blackstone_brick_stairs,"
    "polished_blackstone_stairs,tuff_stairs,polished_tuff_stairs,tuff_brick_stairs,sulfur_stairs,"
    "polished_sulfur_stairs,sulfur_brick_stairs,cinnabar_stairs,polished_cinnabar_stairs,cinnabar_brick_stairs,"
    "cut_copper_stairs,exposed_cut_copper_stairs,weathered_cut_copper_stairs,oxidized_cut_copper_stairs,"
    "waxed_cut_copper_stairs,waxed_exposed_cut_copper_stairs,waxed_weathered_cut_copper_stairs,"
    "waxed_oxidized_cut_copper_stairs,cobbled_deepslate_stairs,polished_deepslate_stairs,deepslate_tile_stairs,"
    "deepslate_brick_stairs",
    "18|chest,furnace,carved_pumpkin,jack_o_lantern,ender_chest,anvil,chipped_anvil,damaged_anvil,"
    "trapped_chest,smoker,blast_furnace,stonecutter,copper_chest,exposed_copper_chest,weathered_copper_chest,"
    "oxidized_copper_chest,waxed_copper_chest,waxed_exposed_copper_chest,waxed_weathered_copper_chest,"
    "waxed_oxidized_copper_chest,copper_golem_statue,exposed_copper_golem_statue,weathered_copper_golem_statue,"
    "oxidized_copper_golem_statue,waxed_copper_golem_statue,waxed_exposed_copper_golem_statue,"
    "waxed_weathered_copper_golem_statue,waxed_oxidized_copper_golem_statue,big_dripleaf_stem",
    "28|redstone_wire,light_weighted_pressure_plate,heavy_weighted_pressure_plate,daylight_detector",
    "29|wheat,pumpkin_stem,melon_stem,carrots,potatoes", "30|farmland",
    "31|oak_sign,spruce_sign,birch_sign,acacia_sign,cherry_sign,jungle_sign,dark_oak_sign,pale_oak_sign,"
    "mangrove_sign,bamboo_sign,white_banner,orange_banner,magenta_banner,light_blue_banner,yellow_banner,"
    "lime_banner,pink_banner,gray_banner,light_gray_banner,cyan_banner,purple_banner,blue_banner,brown_banner,"
    "green_banner,red_banner,black_banner,crimson_sign,warped_sign",
    "32,33,34,35|oak_door,iron_door,spruce_door,birch_door,jungle_door,acacia_door,cherry_door,dark_oak_door,"
    "pale_oak_door,mangrove_door,bamboo_door,crimson_door,warped_door,copper_door,exposed_copper_door,"
    "weathered_copper_door,oxidized_copper_door,waxed_copper_door,waxed_exposed_copper_door,"
    "waxed_weathered_copper_door,waxed_oxidized_copper_door",
    "36|ladder,oak_wall_sign,spruce_wall_sign,birch_wall_sign,acacia_wall_sign,cherry_wall_sign,"
    "jungle_wall_sign,dark_oak_wall_sign,pale_oak_wall_sign,mangrove_wall_sign,bamboo_wall_sign,"
    "skeleton_wall_skull,wither_skeleton_wall_skull,zombie_wall_head,player_wall_head,creeper_wall_head,"
    "dragon_wall_head,piglin_wall_head,white_wall_banner,orange_wall_banner,magenta_wall_banner,"
    "light_blue_wall_banner,yellow_wall_banner,lime_wall_banner,pink_wall_banner,gray_wall_banner,"
    "light_gray_wall_banner,cyan_wall_banner,purple_wall_banner,blue_wall_banner,brown_wall_banner,"
    "green_wall_banner,red_wall_banner,black_wall_banner,white_glazed_terracotta,orange_glazed_terracotta,"
    "magenta_glazed_terracotta,light_blue_glazed_terracotta,yellow_glazed_terracotta,lime_glazed_terracotta,"
    "pink_glazed_terracotta,gray_glazed_terracotta,light_gray_glazed_terracotta,cyan_glazed_terracotta,"
    "purple_glazed_terracotta,blue_glazed_terracotta,brown_glazed_terracotta,green_glazed_terracotta,"
    "red_glazed_terracotta,black_glazed_terracotta,crimson_wall_sign,warped_wall_sign", "37|rail",
    "38,39,31,40|oak_hanging_sign,spruce_hanging_sign,birch_hanging_sign,acacia_hanging_sign,"
    "cherry_hanging_sign,jungle_hanging_sign,dark_oak_hanging_sign,pale_oak_hanging_sign,crimson_hanging_sign,"
    "warped_hanging_sign,mangrove_hanging_sign,bamboo_hanging_sign",
    "41,36,42|oak_wall_hanging_sign,spruce_wall_hanging_sign,birch_wall_hanging_sign,acacia_wall_hanging_sign,"
    "cherry_wall_hanging_sign,jungle_wall_hanging_sign,dark_oak_wall_hanging_sign,pale_oak_wall_hanging_sign,"
    "mangrove_wall_hanging_sign,crimson_wall_hanging_sign,warped_wall_hanging_sign,bamboo_wall_hanging_sign",
    "43,44|lever",
    "45|stone_pressure_plate,oak_pressure_plate,spruce_pressure_plate,birch_pressure_plate,"
    "jungle_pressure_plate,acacia_pressure_plate,cherry_pressure_plate,dark_oak_pressure_plate,"
    "pale_oak_pressure_plate,mangrove_pressure_plate,bamboo_pressure_plate,crimson_pressure_plate,"
    "warped_pressure_plate,polished_blackstone_pressure_plate",
    "46,47|stone_button,oak_button,spruce_button,birch_button,jungle_button,acacia_button,cherry_button,"
    "dark_oak_button,pale_oak_button,mangrove_button,bamboo_button,crimson_button,warped_button,"
    "polished_blackstone_button", "48|snow", "49|nether_portal", "50|cake", "18,51|repeater",
    "52,34,26|oak_trapdoor,spruce_trapdoor,birch_trapdoor,jungle_trapdoor,acacia_trapdoor,cherry_trapdoor,"
    "dark_oak_trapdoor,pale_oak_trapdoor,mangrove_trapdoor,bamboo_trapdoor,iron_trapdoor,crimson_trapdoor,"
    "warped_trapdoor,copper_trapdoor,exposed_copper_trapdoor,weathered_copper_trapdoor,"
    "oxidized_copper_trapdoor,waxed_copper_trapdoor,waxed_exposed_copper_trapdoor,"
    "waxed_weathered_copper_trapdoor,waxed_oxidized_copper_trapdoor", "53|brown_mushroom_block,red_mushroom_block",
    "54|mushroom_stem", "55|pumpkin", "36,56|attached_pumpkin_stem,attached_melon_stem", "57|vine",
    "58|glow_lichen,resin_clump,sculk_vein",
    "59,18,34|oak_fence_gate,spruce_fence_gate,birch_fence_gate,jungle_fence_gate,acacia_fence_gate,"
    "cherry_fence_gate,dark_oak_fence_gate,pale_oak_fence_gate,mangrove_fence_gate,bamboo_fence_gate,"
    "crimson_fence_gate,warped_fence_gate",
    "60|resin_brick_slab,prismarine_slab,prismarine_brick_slab,dark_prismarine_slab,oak_slab,spruce_slab,"
    "birch_slab,jungle_slab,acacia_slab,cherry_slab,dark_oak_slab,pale_oak_slab,mangrove_slab,bamboo_slab,"
    "bamboo_mosaic_slab,stone_slab,smooth_stone_slab,sandstone_slab,cut_sandstone_slab,petrified_oak_slab,"
    "cobblestone_slab,brick_slab,stone_brick_slab,mud_brick_slab,nether_brick_slab,quartz_slab,"
    "red_sandstone_slab,cut_red_sandstone_slab,purpur_slab,polished_granite_slab,smooth_red_sandstone_slab,"
    "mossy_stone_brick_slab,polished_diorite_slab,mossy_cobblestone_slab,end_stone_brick_slab,"
    "smooth_sandstone_slab,smooth_quartz_slab,granite_slab,andesite_slab,red_nether_brick_slab,"
    "polished_andesite_slab,diorite_slab,crimson_slab,warped_slab,blackstone_slab,"
    "polished_blackstone_brick_slab,polished_blackstone_slab,tuff_slab,polished_tuff_slab,tuff_brick_slab,"
    "sulfur_slab,polished_sulfur_slab,sulfur_brick_slab,cinnabar_slab,polished_cinnabar_slab,"
    "cinnabar_brick_slab,cut_copper_slab,exposed_cut_copper_slab,weathered_cut_copper_slab,"
    "oxidized_cut_copper_slab,waxed_cut_copper_slab,waxed_exposed_cut_copper_slab,"
    "waxed_weathered_cut_copper_slab,waxed_oxidized_cut_copper_slab,cobbled_deepslate_slab,"
    "polished_deepslate_slab,deepslate_tile_slab,deepslate_brick_slab",
    "61,62,63,64,65|resin_brick_wall,cobblestone_wall,mossy_cobblestone_wall,brick_wall,prismarine_wall,"
    "red_sandstone_wall,mossy_stone_brick_wall,granite_wall,stone_brick_wall,mud_brick_wall,nether_brick_wall,"
    "andesite_wall,red_nether_brick_wall,sandstone_wall,end_stone_brick_wall,diorite_wall,blackstone_wall,"
    "polished_blackstone_brick_wall,polished_blackstone_wall,tuff_wall,polished_tuff_wall,tuff_brick_wall,"
    "sulfur_wall,polished_sulfur_wall,sulfur_brick_wall,cinnabar_wall,polished_cinnabar_wall,"
    "cinnabar_brick_wall,cobbled_deepslate_wall,polished_deepslate_wall,deepslate_tile_wall,deepslate_brick_wall",
    "66|nether_wart,frosted_ice", "67,68,69|brewing_stand", "70|water_cauldron", "71,72|lava_cauldron",
    "73,70|powder_snow_cauldron", "74,18|end_portal_frame", "75,9|cocoa", "38,9,19|tripwire_hook",
    "38,76,19,77|tripwire", "78,7|command_block,repeating_command_block,chain_command_block",
    "79|skeleton_skull,wither_skeleton_skull,zombie_head,player_head,creeper_head,dragon_head,piglin_head",
    "18,80,81|comparator", "82,83|hopper", "35|sunflower,lilac,rose_bush,peony,tall_grass,large_fern,pitcher_plant",
    "84|chorus_flower", "85|torchflower_crop", "86,35|pitcher_crop", "87|beetroots", "88,19|observer", "89|kelp",
    "90,91|turtle_egg", "90|sniffer_egg", "18,92|dried_ghast",
    "93|dead_tube_coral_wall_fan,dead_brain_coral_wall_fan,dead_bubble_coral_wall_fan,dead_fire_coral_wall_fan,"
    "dead_horn_coral_wall_fan,tube_coral_wall_fan,brain_coral_wall_fan,bubble_coral_wall_fan,"
    "fire_coral_wall_fan,horn_coral_wall_fan", "94,95|sea_pickle", "96,97|bamboo", "98|bubble_column",
    "99,100|scaffolding", "9|loom", "7,34|barrel", "101,9|grindstone", "18,19|lectern", "102,103,104|bell",
    "2|lantern,soul_lantern,copper_lantern,exposed_copper_lantern,weathered_copper_lantern,"
    "oxidized_copper_lantern,waxed_copper_lantern,waxed_exposed_copper_lantern,waxed_weathered_copper_lantern,"
    "waxed_oxidized_copper_lantern", "105,18|campfire,soul_campfire", "106|sweet_berry_bush", "107|weeping_vines",
    "108|twisting_vines", "109|structure_block", "110,111|jigsaw", "112|composter", "9,113|bee_nest,beehive",
    "114|respawn_anchor",
    "115,116|candle,white_candle,orange_candle,magenta_candle,light_blue_candle,yellow_candle,lime_candle,"
    "pink_candle,gray_candle,light_gray_candle,cyan_candle,purple_candle,blue_candle,brown_candle,green_candle,"
    "red_candle,black_candle",
    "116|candle_cake,white_candle_cake,orange_candle_cake,magenta_candle_cake,light_blue_candle_cake,"
    "yellow_candle_cake,lime_candle_cake,pink_candle_cake,gray_candle_cake,light_gray_candle_cake,"
    "cyan_candle_cake,purple_candle_cake,blue_candle_cake,brown_candle_cake,green_candle_cake,red_candle_cake,"
    "black_candle_cake", "117|amethyst_cluster,large_amethyst_bud,medium_amethyst_bud,small_amethyst_bud",
    "118|potent_sulfur", "119|sculk_sensor", "18,119|calibrated_sculk_sensor", "120|sculk_catalyst",
    "121,122|sculk_shrieker",
    "116,19|copper_bulb,exposed_copper_bulb,weathered_copper_bulb,oxidized_copper_bulb,waxed_copper_bulb,"
    "waxed_exposed_copper_bulb,waxed_weathered_copper_bulb,waxed_oxidized_copper_bulb",
    "7,19|lightning_rod,exposed_lightning_rod,weathered_lightning_rod,oxidized_lightning_rod,"
    "waxed_lightning_rod,waxed_exposed_lightning_rod,waxed_weathered_lightning_rod,waxed_oxidized_lightning_rod",
    "123,124|pointed_dripstone,sulfur_spike", "125|cave_vines", "126,18|pink_petals,wildflowers",
    "127,18|leaf_litter", "128,129,18|big_dripleaf", "130,35|small_dripleaf", "103|decorated_pot",
    "131,132,8|crafter", "133,134|trial_spawner", "18,133,135|vault", "136,137,138,139,140|pale_moss_carpet",
    "141|pale_hanging_moss",
    "142,143,144,146|acacia_fence,bamboo_fence,birch_fence,black_stained_glass_pane,blue_stained_glass_pane,"
    "brown_stained_glass_pane,cherry_fence,copper_bars,crimson_fence,cyan_stained_glass_pane,dark_oak_fence,"
    "exposed_copper_bars,glass_pane,gray_stained_glass_pane,green_stained_glass_pane,iron_bars,jungle_fence,"
    "light_blue_stained_glass_pane,light_gray_stained_glass_pane,lime_stained_glass_pane,"
    "magenta_stained_glass_pane,mangrove_fence,nether_brick_fence,oak_fence,orange_stained_glass_pane,"
    "oxidized_copper_bars,pale_oak_fence,pink_stained_glass_pane,purple_stained_glass_pane,"
    "red_stained_glass_pane,spruce_fence,tripwire,warped_fence,waxed_copper_bars,waxed_exposed_copper_bars,"
    "waxed_oxidized_copper_bars,waxed_weathered_copper_bars,weathered_copper_bars,white_stained_glass_pane,"
    "yellow_stained_glass_pane", "142,143,144,145,146,153|chorus_plant", "142,143,144,145,146|fire",
    "147|acacia_stairs,andesite_stairs,bamboo_mosaic_stairs,bamboo_stairs,birch_stairs,blackstone_stairs,"
    "brick_stairs,cherry_stairs,cinnabar_brick_stairs,cinnabar_stairs,cobbled_deepslate_stairs,"
    "cobblestone_stairs,crimson_stairs,cut_copper_stairs,dark_oak_stairs,dark_prismarine_stairs,"
    "deepslate_brick_stairs,deepslate_tile_stairs,diorite_stairs,end_stone_brick_stairs,"
    "exposed_cut_copper_stairs,granite_stairs,jungle_stairs,mangrove_stairs,mossy_cobblestone_stairs,"
    "mossy_stone_brick_stairs,mud_brick_stairs,nether_brick_stairs,oak_stairs,oxidized_cut_copper_stairs,"
    "pale_oak_stairs,polished_andesite_stairs,polished_blackstone_brick_stairs,polished_blackstone_stairs,"
    "polished_cinnabar_stairs,polished_deepslate_stairs,polished_diorite_stairs,polished_granite_stairs,"
    "polished_sulfur_stairs,polished_tuff_stairs,prismarine_brick_stairs,prismarine_stairs,purpur_stairs,"
    "quartz_stairs,red_nether_brick_stairs,red_sandstone_stairs,resin_brick_stairs,sandstone_stairs,"
    "smooth_quartz_stairs,smooth_red_sandstone_stairs,smooth_sandstone_stairs,spruce_stairs,stone_brick_stairs,"
    "stone_stairs,sulfur_brick_stairs,sulfur_stairs,tuff_brick_stairs,tuff_stairs,warped_stairs,"
    "waxed_cut_copper_stairs,waxed_exposed_cut_copper_stairs,waxed_oxidized_cut_copper_stairs,"
    "waxed_weathered_cut_copper_stairs,weathered_cut_copper_stairs", "148,149,150,151|redstone_wire", "152|repeater",
    "154|scaffolding",
};
}
