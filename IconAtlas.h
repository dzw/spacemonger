#pragma once

#include <windows.h>
#include <string>
#include <vector>

// Wink Common Icon library, as embedded in SpaceMonger 2.1: a 128x224 PNG
// atlas of 16x16 icons, 8 columns by 14 rows, addressed with 1-based indices.
// File icons are drawn at 2x (32x32, nearest neighbor) above the label stack;
// folder headers use a small (11x11) smoothly scaled folder glyph.
//
// This header is included from both precompiled-header TUs (where Stdafx.h
// turns `bool` into `char`) and plain TUs, so the public API uses BOOL only.
class IconAtlas
{
public:
	IconAtlas();
	~IconAtlas();

	BOOL EnsureLoaded();

	// 1-based atlas index for a file name; 1 (closed folder) for folders,
	// 3 (blank page) when nothing in classify.txt matches.
	int Classify(const wchar_t *name, BOOL isFolder) const;

	// size == 32 gives the crisp pixel-doubled file icon; other sizes are
	// smoothly scaled (what the original did for folder-header icons).
	void Draw(HDC hdc, int iconIndex, int x, int y, int size);

	BOOL Loaded() const { return m_atlasDc != NULL; }

private:
	BOOL LoadResources();
	BOOL LoadAtlas(const void *data, DWORD size);
	void LoadClassify(const char *text, DWORD size);
	HDC ScaledIcon(int iconIndex, int size);

	HDC m_atlasDc;
	HBITMAP m_atlasBitmap;
	BYTE *m_atlasBits;
	int m_atlasWidth;
	int m_atlasHeight;

	struct Rule {
		std::wstring pattern;
		int icon;
	};
	std::vector<Rule> m_rules;

	// Cached scaled icons, keyed by atlas index; one table per cached size.
	struct ScaledCache {
		int size;
		HDC dc[113];
		HBITMAP bitmap[113];
	};
	std::vector<ScaledCache> m_cache;
};
