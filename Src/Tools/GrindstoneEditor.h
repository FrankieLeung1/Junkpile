#pragma once

class TextEditor;
class LuaTableResource;
class File;
class GrindstoneEditor
{
public:
	GrindstoneEditor();
	~GrindstoneEditor();

	void imgui();

protected:
	std::string loadData();

protected:
	ResourcePtr<LuaTableResource> m_data;
	std::vector<char> m_rewards;
	std::vector<char> m_entities;
	ResourcePtr<Rendering::Texture> m_doorTexture;
	std::vector<std::size_t> m_creeps;

	std::vector<ResourcePtr<Rendering::Texture>> m_creepTextures;

	TextEditor* m_textEditor;
};