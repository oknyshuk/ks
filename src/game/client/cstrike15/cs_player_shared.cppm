module ks.client:cstrike15.cs_player_shared;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;


struct HalloweenMaskModelStruct
{
	const char* model;
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModels[] =
{
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_hoxton.mdl" },
	{ "models/player/holiday/facemasks/porcelain_doll.mdl" },
	{ "models/player/holiday/facemasks/facemask_skull.mdl" },	
	{ "models/player/holiday/facemasks/facemask_samurai.mdl" },	
	{ "models/player/holiday/facemasks/evil_clown.mdl" },
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_wolf.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_bunny_gold.mdl" },
	{ "models/player/holiday/facemasks/facemask_anaglyph.mdl" },
	{ "models/player/holiday/facemasks/facemask_porcelain_doll_kabuki.mdl" },
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_dallas.mdl" },
	{ "models/player/holiday/facemasks/facemask_pumpkin.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_bloody.mdl" },
	{ "models/player/holiday/facemasks/facemask_devil_plastic.mdl" },	
	{ "models/player/holiday/facemasks/facemask_boar.mdl" },	
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_chains.mdl" },	
	{ "models/player/holiday/facemasks/facemask_tiki.mdl" },
	{ "models/player/holiday/facemasks/facemask_bunny.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_gold.mdl" },
	{ "models/player/holiday/facemasks/facemask_zombie_fortune_plastic.mdl" },
	{ "models/player/holiday/facemasks/facemask_chicken.mdl" },
	{ "models/player/holiday/facemasks/facemask_skull_gold.mdl" },	
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModelsCompetitive[] =
{
	{ "models/player/holiday/facemasks/facemask_samurai.mdl" },
	{ "models/player/holiday/facemasks/facemask_boar.mdl" },
	{ "models/player/holiday/facemasks/facemask_zombie_fortune_plastic.mdl" },
	{ "models/player/holiday/facemasks/facemask_porcelain_doll_kabuki.mdl" },
	{ "models/player/holiday/facemasks/facemask_pumpkin.mdl" },

	{ "models/player/holiday/facemasks/facemask_hoxton.mdl" },
	{ "models/player/holiday/facemasks/facemask_chains.mdl" },
	{ "models/player/holiday/facemasks/evil_clown.mdl" },
	{ "models/player/holiday/facemasks/facemask_dallas.mdl" },
	{ "models/player/holiday/facemasks/facemask_wolf.mdl" },
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModelsTF2[] =
{
	{ "models/player/holiday/facemasks/facemask_tf2_demo_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_engi_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_heavy_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_medic_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_pyro_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_scout_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_sniper_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_soldier_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_spy_model.mdl" },
};
