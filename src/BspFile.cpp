#include "BspFile.h"

#include "FileSystem.h"

#include <cstring>

namespace lbsp
{

void BspWriter::SetLumpBytes(int lump, const uint8_t* data, size_t size, int version)
{
	if (lump < 0 || lump >= HEADER_LUMPS)
	{
		return;
	}
	Lumps[lump].bytes.assign(data, data + size);
	Lumps[lump].version = version;
	Lumps[lump].bSet = true;
}

void BspWriter::SetLumpString(int lump, const std::string& text, int version)
{
	// Entity text is null-terminated; the terminator is part of the lump, not padding.
	std::vector<uint8_t> bytes(text.begin(), text.end());
	bytes.push_back(0);
	SetLumpBytes(lump, bytes.data(), bytes.size(), version);
}

void BspWriter::AddGameLump(int32_t id, uint16_t version, std::vector<uint8_t> data)
{
	GameLump lump;
	lump.id = id;
	lump.version = version;
	lump.data = std::move(data);
	GameLumps.push_back(std::move(lump));
}

bool BspWriter::Write(const std::string& path, std::string* outError) const
{
	std::vector<uint8_t> file;
	file.resize(sizeof(dheader_t));

	dheader_t header;
	header.ident = BSP_IDENT;
	header.version = BSP_VERSION;
	header.mapRevision = MapRevision;

	for (int i = 0; i < HEADER_LUMPS; ++i)
	{
		const LumpData& lump = Lumps[i];
		header.lumps[i].version = lump.version;
		if (i == LUMP_GAME_LUMP && !GameLumps.empty())
		{
			// dgamelumpheader_t, then a dgamelump_t per lump (id, flags, version, fileofs, filelen), then the data.
			const size_t start = file.size();
			auto putInt = [&file](int32_t v) { const uint8_t* b = (const uint8_t*)&v; file.insert(file.end(), b, b + 4); };
			auto putShort = [&file](uint16_t v) { const uint8_t* b = (const uint8_t*)&v; file.insert(file.end(), b, b + 2); };
			putInt((int32_t)GameLumps.size());
			size_t dataOfs = start + 4 + GameLumps.size() * 16;
			for (const GameLump& g : GameLumps)
			{
				putInt(g.id);
				putShort(0);
				putShort(g.version);
				putInt((int32_t)dataOfs);
				putInt((int32_t)g.data.size());
				dataOfs += g.data.size();
			}
			for (const GameLump& g : GameLumps)
			{
				file.insert(file.end(), g.data.begin(), g.data.end());
			}
			header.lumps[i].fileofs = (int32_t)start;
			header.lumps[i].filelen = (int32_t)(file.size() - start);
			while ((file.size() & 3) != 0)
			{
				file.push_back(0);
			}
			continue;
		}
		if (!lump.bSet || lump.bytes.empty())
		{
			// An empty lump still needs a plausible offset: some readers seek to it before checking the length.
			header.lumps[i].fileofs = (int32_t)file.size();
			header.lumps[i].filelen = 0;
			continue;
		}
		header.lumps[i].fileofs = (int32_t)file.size();
		header.lumps[i].filelen = (int32_t)lump.bytes.size();
		file.insert(file.end(), lump.bytes.begin(), lump.bytes.end());
		while ((file.size() & 3) != 0)
		{
			file.push_back(0);
		}
	}

	std::memcpy(file.data(), &header, sizeof(header));
	if (!WriteWholeFile(path, file.data(), file.size()))
	{
		if (outError)
		{
			*outError = "could not write " + path;
		}
		return false;
	}
	return true;
}

}	// namespace lbsp
