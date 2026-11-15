#include "TreemapLayout.h"
#include <windows.h>
#include <algorithm>
#include <math.h>

// Per-entry size for the active map mode.  Layout only: title bars and
// tooltips read the raw arrays themselves.  All modes keep entries visible
// (sizes clamp to at least 1) except Logical, whose zero-size entries
// already vanish in the split loop (matching the historical behavior).
static si64 EntrySize(CFolder *folder, ui32 index, const TreemapConfig &config)
{
	si64 size;

	switch (config.sizemode) {
	case SIZEMODE_PHYSICAL:
		size = (si64)folder->actualsizes[index];
		if (size <= 0) size = 1;
		return size;
	case SIZEMODE_UNION:
		return 1;
	case SIZEMODE_LOG:
		size = (si64)folder->sizes[index];
		if (size < 1) size = 1;
		return (si64)(log((double)size) + 1.0);
	case SIZEMODE_FOLDER:
		if (folder->children[index] != nullptr) return (si64)folder->sizes[index];
		return 1;
	default:
		return (si64)folder->sizes[index];
	}
}

void TreemapEngine::GetMinDimensions(int density, int dpi, int &outHMin, int &outVMin)
{
	static const int minsizes[][2] = {
		{ 96, 64, },
		{ 64, 48, },
		{ 48, 32, },
		{ 32, 24, },
		{ 24, 16, },
		{ 16, 12, },
		{ 8,  6,  },
	};

	int d = density + 3;
	if (d < 0) d = 0;
	if (d > 6) d = 6;
	if (dpi <= 0) dpi = 96;

	outHMin = MulDiv(minsizes[d][0], dpi, 96);
	outVMin = MulDiv(minsizes[d][1], dpi, 96);
}

static void AddNode(
	std::vector<TreemapNode> &nodes,
	CFolder *source, ui32 index,
	si32 depth, si16 x, si16 y, si16 w, si16 h, ui32 flags,
	const TreemapConfig &config)
{
	TreemapNode node;
	wchar_t c = 0;

	if (source != nullptr && index != (ui32)-1) {
		node.name = source->names[index];
		if (node.name != nullptr) c = node.name[0];
	} else {
		node.name = nullptr;
	}

	if (c == L'*' || c == L'<' || c == L'>' || c == L'?' || c == L'|') {
		node.depth = -1;
		flags |= TREEMAP_FLAG_SPECIAL;
		if (c == L'|') flags |= TREEMAP_FLAG_UNAVAILABLE;
	} else {
		node.depth = depth;
	}

	node.flags = flags;
	node.source = source;
	node.index = index;
	node.x = (si16)(x + config.offsetX);
	node.y = y;
	node.w = w;
	node.h = h;

	nodes.push_back(node);
}

static void ComputeLayoutInternal(
	int x, int y, int w, int h,
	CFolder *folder,
	int depth,
	const TreemapConfig &config,
	int hmin, int vmin,
	std::vector<TreemapNode> &outNodes);

static void SizeFolders(
	int x, int y, int w, int h,
	CFolder *folder,
	int *index, int *scratch, int numindices, int depth,
	const TreemapConfig &config,
	int hmin, int vmin,
	std::vector<TreemapNode> &outNodes)
{
	if (folder == nullptr || numindices <= 0) return;

	int numlist1 = 0, numlist2 = 0, largest;
	int list2_back = numindices;
	si64 list1sum = 0, list2sum = 0, bignum;
	int x1, y1, w1, h1;
	int x2, y2, w2, h2;
	int split;

	// Split the lists evenly. We assume the sizes are sorted
	// in descending order. Overall, this is a greedy algorithm,
	// so it should produce fairly good results.
	for (largest = 0; largest < numindices; largest++) {
		bignum = EntrySize(folder, (ui32)index[largest], config);
		if (folder->names[index[largest]] != nullptr
			&& folder->names[index[largest]][0] == L'<'
			&& !config.showFreeSpace) {
			bignum = 0;
		}
		if (folder->names[index[largest]] != nullptr
			&& folder->names[index[largest]][0] == L'|'
			&& !config.showUnscanned) {
			bignum = 0;
		}
		if (bignum != 0) {
			if (list1sum <= list2sum) {
				scratch[numlist1++] = index[largest];
				list1sum += bignum;
			} else {
				scratch[--list2_back] = index[largest];
				list2sum += bignum;
				numlist2++;
			}
		}
	}

	// Don't bother if the files have no space
	if (list1sum + list2sum <= 0) {
		return;
	}

	// Copy lists back into the index array
	for (int i = 0; i < numlist1; i++) {
		index[i] = scratch[i];
	}
	for (int i = 0; i < numlist2; i++) {
		index[numlist1 + i] = scratch[numindices - 1 - i];
	}

	// Calculate aspect ratio with bias to determine split axis
	int wbias = 8, hbias = 8;
	if (config.bias > 0) {
		wbias = config.bias + 8;
	} else if (config.bias < 0) {
		hbias = -config.bias + 8;
	}

	if (((w * wbias) / 8) > ((h * hbias) / 8)) {
		split = (int)(((si64)w * list1sum) / (list1sum + list2sum));
		x1 = x; y1 = y; w1 = split; h1 = h;
		x2 = x + split; y2 = y; w2 = w - split; h2 = h;
	} else {
		split = (int)(((si64)h * list1sum) / (list1sum + list2sum));
		x1 = x; y1 = y; w1 = w; h1 = split;
		x2 = x; y2 = y + split; w2 = w; h2 = h - split;
	}

	// Subdivision continues well below the density minimum (hmin/vmin only
	// gate expanding a child folder's contents).  The original 2.1 keeps
	// splitting until cells are a few pixels wide, which is what produces
	// its dense micro-box texture and the clipped labels on small blocks;
	// collapsing a whole sub-threshold region into one flat slab (the old
	// behaviour) made dense folders look like a handful of empty plates.
	// The floor bounds the node count to roughly area/(floor*floor).
	const int floorW = 4, floorH = 4;

	// Subdivide list1
	if (numlist1 > 1 && w1 > floorW && h1 > floorH) {
		SizeFolders(x1, y1, w1, h1, folder, index, scratch, numlist1, depth, config, hmin, vmin, outNodes);
	} else if (numlist1 == 1) {
		AddNode(outNodes, folder, index[0],
			depth, (si16)x1, (si16)y1, (si16)w1, (si16)h1,
			(folder->children[index[0]] != nullptr ? TREEMAP_FLAG_FOLDER : TREEMAP_FLAG_NONE),
			config);
		if (folder->children[index[0]] != nullptr && w1 > hmin && h1 > vmin) {
			ComputeLayoutInternal(x1 + 3, y1 + 12, w1 - 6, h1 - 15,
				folder->children[index[0]], depth + 1, config, hmin, vmin, outNodes);
		}
	} else if (numlist1 > 0) {
		// More items than remaining pixels: one depth-colored slab.
		AddNode(outNodes, folder, (ui32)-1, depth, (si16)x1, (si16)y1, (si16)w1, (si16)h1, TREEMAP_FLAG_NONE, config);
	}

	// Subdivide list2
	if (numlist2 > 1 && w2 > floorW && h2 > floorH) {
		SizeFolders(x2, y2, w2, h2, folder, index + numlist1, scratch, numlist2, depth, config, hmin, vmin, outNodes);
	} else if (numlist2 == 1) {
		AddNode(outNodes, folder, index[numlist1],
			depth, (si16)x2, (si16)y2, (si16)w2, (si16)h2,
			(folder->children[index[numlist1]] != nullptr ? TREEMAP_FLAG_FOLDER : TREEMAP_FLAG_NONE),
			config);
		if (folder->children[index[numlist1]] != nullptr && w2 > hmin && h2 > vmin) {
			ComputeLayoutInternal(x2 + 3, y2 + 12, w2 - 6, h2 - 15,
				folder->children[index[numlist1]], depth + 1, config, hmin, vmin, outNodes);
		}
	} else if (numlist2 > 0) {
		AddNode(outNodes, folder, (ui32)-1, depth, (si16)x2, (si16)y2, (si16)w2, (si16)h2, TREEMAP_FLAG_NONE, config);
	}
}

static void ComputeLayoutInternal(
	int x, int y, int w, int h,
	CFolder *folder,
	int depth,
	const TreemapConfig &config,
	int hmin, int vmin,
	std::vector<TreemapNode> &outNodes)
{
	if (folder == nullptr || folder->cur == 0 || w <= 0 || h <= 0) return;

	// Hidden entries (the original's Hide command) are excluded up front, so
	// the remaining entries rescale to fill the space.
	std::vector<int> indices;
	indices.reserve(folder->cur);
	for (unsigned int i = 0; i < folder->cur; i++) {
		if (config.hiddenFilter != nullptr
			&& config.hiddenFilter(config.hiddenContext, folder, (ui32)i))
			continue;
		indices.push_back((int)i);
	}
	if (indices.empty()) return;

	// The greedy split in SizeFolders assumes sizes in descending order.
	// Finalized trees are already sorted, but live scan trees are in
	// insertion order; stable_sort keeps finalized layouts unchanged.
	std::stable_sort(indices.begin(), indices.end(),
		[folder, &config](int a, int b) {
		return EntrySize(folder, (ui32)a, config) > EntrySize(folder, (ui32)b, config);
	});

	std::vector<int> scratch(folder->cur);
	SizeFolders(x, y, w, h, folder, indices.data(), scratch.data(), (int)indices.size(), depth, config, hmin, vmin, outNodes);
}

void TreemapEngine::ComputeLayout(
	int x, int y, int w, int h,
	CFolder *root,
	int startDepth,
	const TreemapConfig &config,
	std::vector<TreemapNode> &outNodes)
{
	outNodes.clear();
	if (root == nullptr || root->cur == 0 || w <= 0 || h <= 0) return;

	int hmin = 0, vmin = 0;
	GetMinDimensions(config.density, config.dpi, hmin, vmin);

	ComputeLayoutInternal(x, y, w, h, root, startDepth, config, hmin, vmin, outNodes);
}

const TreemapNode* TreemapEngine::HitTestItem(
	const std::vector<TreemapNode> &nodes,
	int px, int py)
{
	const TreemapNode *best = nullptr;

	for (const auto &cur : nodes) {
		if (px > cur.x && py > cur.y && px < cur.x + cur.w && py < cur.y + cur.h) {
			if (cur.IsFolder()) {
				if (px < cur.x + 3 || py < cur.y + 12 || px > cur.x + cur.w - 3 || py > cur.y + cur.h - 3) {
					best = &cur;
					break;
				}
			} else {
				best = &cur;
				break;
			}
		}
	}

	if (best != nullptr && (best->name == nullptr || best->IsSpecial())) {
		best = nullptr;
	}

	return best;
}

const TreemapNode* TreemapEngine::HitTestContainer(
	const std::vector<TreemapNode> &nodes,
	int px, int py)
{
	const TreemapNode *best = nullptr;
	int min_left = -32768, min_top = -32768, min_right = 32767, min_bottom = 32767;

	for (const auto &cur : nodes) {
		if (cur.IsFolder()
			&& px > cur.x && py > cur.y
			&& px < cur.x + cur.w && py < cur.y + cur.h
			&& cur.x >= min_left && cur.y >= min_top
			&& cur.x + cur.w <= min_right && cur.y + cur.h <= min_bottom) {
			min_left = cur.x;
			min_top = cur.y;
			min_right = cur.x + cur.w;
			min_bottom = cur.y + cur.h;
			best = &cur;
		}
	}

	return best;
}
