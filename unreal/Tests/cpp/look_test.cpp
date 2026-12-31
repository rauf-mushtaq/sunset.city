// SunsetCityLookText.h: the same person kept once, and a few words for a look from its parts' names. Built by tests/unrealcode.mjs with warnings as errors.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityLookText.h"

#include <cstdio>

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, (!bOk && !Detail.empty()) ? "  -> " : "", (!bOk ? Detail.c_str() : ""));
	if (!bOk) ++Failed;
}

using namespace SunsetLookText;

static FLook Sample()
{
	FLook L;
	L.Name = "Tall woman in a hoodie";
	L.Radius = 36.5;
	L.HalfHeight = 91.25;
	L.MeshPlace = { { 0, 0, -91.25, 0, -90, 0, 1, 1, 1 } };
	FPart Body;
	Body.Class = "/Script/Engine.SkeletalMeshComponent";
	Body.Sets = { { "SkinnedAsset", "/Game/Crowd/Bodies/f_tal_nrw_body.f_tal_nrw_body" }, { "AnimClass", "/Game/Crowd/ABP_Crowd.ABP_Crowd_C" } };
	FMaterial Skin;
	Skin.Parent = "/Game/Crowd/M_Skin.M_Skin";
	Skin.Scalars = { { "Tone", 0.375 }, { "Freckles", 0.0 } };
	Skin.Vectors = { { "Tint", { { 0.8, 0.55, 0.42, 1.0 } } } };
	Skin.Textures = { { "Detail", "/Game/Crowd/T_Skin_D.T_Skin_D" } };
	Body.Materials = { Skin };
	L.Parts.push_back(Body);
	FPart Top;
	Top.Class = "/Script/Engine.SkeletalMeshComponent";
	Top.Parent = 0;
	Top.Leader = 0;
	Top.Place = { { 0.5, -1.25, 2, 0, 0, 0, 1, 1, 1 } };
	Top.Sets = { { "SkinnedAsset", "/Game/Crowd/Tops/f_tal_nrw_top_hoodie.f_tal_nrw_top_hoodie" } };
	Top.Materials.resize(3);
	Top.Materials[2].Asset = "/Game/Crowd/MI_Hoodie_Red.MI_Hoodie_Red";
	L.Parts.push_back(Top);
	FPart Hair;
	Hair.Class = "/Script/HairStrandsCore.GroomComponent";
	Hair.Parent = 1;
	Hair.Socket = "head";
	Hair.bHidden = true;
	Hair.Sets = { { "GroomAsset", "/Game/Crowd/Hair/Bob.Bob" } };
	L.Parts.push_back(Hair);
	return L;
}

int main()
{
	const FLook L = Sample();
	FLook Tabbed = L;
	Tabbed.Parts[0].Sets[0].second = "two\twords\nand a line";
	Check("a tab or a line end in a name does not break a line", Write(Tabbed).find("two words and a line\n") != std::string::npos);

	std::printf("the same person, kept once\n");
	FLook Renamed = L;
	Renamed.Name = "someone else";
	Check("the name does not count", KeyOf(L) == KeyOf(Renamed));
	FLook Redder = L;
	Redder.Parts[0].Materials[0].Vectors[0].second[0] = 0.81;
	Check("another colour of skin is another person", KeyOf(L) != KeyOf(Redder));
	FLook Coat = L;
	Coat.Parts[1].Sets[0].second = "/Game/Crowd/Tops/f_tal_nrw_top_coat.f_tal_nrw_top_coat";
	Check("so are other clothes", KeyOf(L) != KeyOf(Coat));
	Check("sixteen hex digits", KeyOf(L).size() == 16);

	std::printf("a few words for a look\n");
	auto Says = [](const std::vector<std::string>& Names, const std::string& Want)
	{
		const std::string Got = Describe(Names);
		Check(("\"" + Want + "\"").c_str(), Got == Want, Got);
	};
	Says({ "f_tal_nrw_body", "f_tal_nrw_top_hoodie", "f_tal_nrw_btm_jeans", "f_tal_nrw_shs_sneakers" }, "Tall woman in a hoodie and jeans");
	Says({ "SKM_m_med_ovw_body", "m_med_ovw_top_jacket_leather", "m_med_ovw_top_shirt", "m_med_ovw_btm_trousers" }, "Heavy-set man in a jacket, a shirt and trousers");
	Says({ "m_srt_unw_body", "m_srt_unw_outfit_suit", "Hat_Beanie" }, "Short, slim man in a suit and a beanie");
	Says({ "f_med_nrw_body", "f_med_nrw_btm_pants", "f_med_nrw_btm_leggings" }, "Woman in trousers and leggings");
	Says({ "Body_Generic", "Top_Apron" }, "Person in an apron");
	Says({ "SK_Body", "Mesh_003" }, "");

	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
