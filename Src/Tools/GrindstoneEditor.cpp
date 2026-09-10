#include "stdafx.h"
#include "GrindstoneEditor.h"
#include "../LuaHelpers.h"
#include "ImGuiColorTextEdit/TextEditor.h"
#include "../Files/File.h"
#include "../Rendering/Texture.h"
#include "../Rendering/Unit.h"

extern const char* exampleLevelText;

GrindstoneEditor::GrindstoneEditor():
m_data(NewPtr, "Scripts/Grindstone/GrindstoneData.lua", 0),
m_doorTexture(NewPtr, "Art/Grindstone/door1.png"),
m_textEditor(nullptr)
{
	m_textEditor = new TextEditor;
	auto lang = TextEditor::LanguageDefinition::C();
	m_textEditor->SetLanguageDefinition(lang);
	m_textEditor->SetText(exampleLevelText);

	m_creeps.assign(7 * 7, 0);
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/red.png"));
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/blue.png"));
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/green.png"));
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/slob.png"));
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/thief.png"));
	m_creepTextures.push_back(ResourcePtr<Rendering::Texture>(NewPtr, "Art/Grindstone/elite.png"));
}

GrindstoneEditor::~GrindstoneEditor()
{
	delete m_textEditor;
}

std::string GrindstoneEditor::loadData()
{
	if (!m_rewards.empty())
		return "";

	std::tuple<int, std::string> e;
	if (m_data.error(&e))
		return std::get<1>(e);

	auto loadIntoVector = [](const LuaTable& data, std::vector<char>& vector)
	{
		vector.reserve(2048);
		for (int i = 1; i <= data.getLength(); ++i)
		{
			std::string name = data.get<std::string>(i);
			for (auto c : name)
				vector.push_back(c);

			vector.push_back('\0');
		}
		vector.push_back('\0');
	};

	loadIntoVector(m_data->get<LuaTable>("rewards"), m_rewards);
	loadIntoVector(m_data->get<LuaTable>("entities"), m_entities);

	return "";
}

void GrindstoneEditor::imgui()
{
	static bool mainOpened = true;
	if (!mainOpened)
	{
		ResourcePtr<VulkanFramework> vf;
		vf->setShouldQuit(true);
		return;
	}

	std::string error = loadData();
	if (!error.empty())
	{
		ImGui::OpenPopup("Error");
		if (ImGui::BeginPopupModal("Delete?", NULL, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::Text("Failed to read Grindstone.lua\n %s\n", error);
			ImGui::EndPopup();
		}
		return;
	}

	for (auto& texture : m_creepTextures)
	{
		if (!texture->getVkImage())
		{
			ResourcePtr<VulkanFramework> vf;
			vf->uploadTexture(&(*texture));
		}
	}

	ImGui::Begin("Grindstone", &mainOpened);

	ImGui::Columns(2);

	ImGui::ImageButton(m_doorTexture, ImVec2(320.0f, 180.0f));
	for (int x = 0; x < 7; x++)
	{
		for (int y = 0; y < 7; y++)
		{
			if(y > 0)
				ImGui::SameLine();

			int i = x + (y * 7);
			ImGui::PushID(i);
			if (ImGui::ImageButton(m_creepTextures[m_creeps[i]], ImVec2(32, 32)))
				ImGui::OpenPopup("CreepSelection");

			if (ImGui::BeginPopup("CreepSelection"))
			{
				for (int creepIndex = 0; creepIndex < m_creepTextures.size(); creepIndex++)
				{
					if((creepIndex % 3) != 0)
						ImGui::SameLine();

					if (ImGui::ImageButton(m_creepTextures[creepIndex], ImVec2(32, 32)))
					{
						m_creeps[i] = creepIndex;
						ImGui::CloseCurrentPopup();
					}
				}
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
	}

	ImGui::NextColumn();

	char name[256] = { '\0' }; ImGui::InputText("Name", name, 256);
	char bg[256] = { '\0' }; ImGui::InputText("bg", bg, 256);
	char amb[256] = { '\0' }; ImGui::InputText("amb", amb, 256);
	char song[256] = { '\0' }; ImGui::InputText("song", song, 256);
	char intro[256] = { '\0' }; ImGui::InputText("Intro", intro, 256);

	static int currentEntity = 0;
	static int currentReward = 0;
	ImGui::Combo("Entities", &currentEntity, &m_entities.front());
	ImGui::Combo("Rewards", &currentReward, &m_rewards.front());

	int moves = 0; ImGui::InputInt("moves", &moves);
	int AggroRate = 0; ImGui::InputInt("AggroRate", &AggroRate);
	int DoorPower = 0; ImGui::InputInt("DoorPower", &DoorPower);
	int goalCreeps = 0; ImGui::InputInt("goalCreeps", &goalCreeps);
	int goalCrowns = 0; ImGui::InputInt("goalCrowns", &goalCrowns);
	int goalBigChests = 0; ImGui::InputInt("goalBigChests", &goalBigChests);
	int purples = 0; ImGui::InputInt("purples", &purples);
	int blues = 0; ImGui::InputInt("blues", &blues);
	int oranges = 0; ImGui::InputInt("oranges", &oranges);
	int reds = 0; ImGui::InputInt("reds", &reds);
	int greens = 0; ImGui::InputInt("greens", &greens);
	int spawnWait = 0; ImGui::InputInt("spawn wait", &spawnWait);

	static bool thief = false;
	ImGui::Checkbox("Thief", &thief);
	ImGui::Button("Save");

	ImGui::Columns();

	ImGui::End();

	ImGui::Begin("Code");

	m_textEditor->Render("GrindstoneEditor");

	ImGui::End();
}

const char* exampleLevelText = R"ABC({
name           "TUT_2_MO_COLOURS" /////////////////////currently in flow
moves          3
background     CAVES
intro          AttackPowerTutorial

goalCreeps     25
//goalCrowns     1
//goalBigChests  1


song            Puzz
ambience        Frozen_Battle



agroRate       2 //was 1
doorPower      1

blues          20
oranges        100
purples        0
reds           100


noThief


entity:
type           OBJECT_BLOCK
code           a


entity:
type           OBJECT_WOOD_CRATE_STANDARD
code           b

entity:
type           ENEMY_CREEP
code           t
colour         BLUE
spawnWait	   99999999 //This is a dumb hack. This spawn wait is changed to 0 by tutorial code. Please don't change the letter code from `t`.

layout:
---a---
-t----b
b------
at----a
att---a
aa-p-aa
aaa-aaa

})ABC";