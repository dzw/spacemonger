#include "TreemapLayout.h"
#include <windows.h>
#include <algorithm>
#include <math.h>
#include <unordered_map>

// Per-mode weight of a file entry.  2.1 buckets Logical sizes to whole KiB
// (rounding up), which is what produces its characteristic split positions
// and tie grouping; Physical keeps raw allocated bytes.
static si64 FileWeight(CFolder *folder, ui32 index, const TreemapConfig &config)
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
		return 1;
	default:
		size = (si64)folder->sizes[index];
		return size > 0 ? (size + 1023) / 1024 : 0;
	}
}

// 2.1 weights a folder by the recursive sum of its children's weights (its
// running totals at +56/+72 etc.); the folder's own byte size never enters
// the map.  Per-mode folder constants add on top of that sum.
static si64 FolderConstant(const TreemapConfig &config)
{
	switch (config.sizemode) {
	case SIZEMODE_LOG:
	case SIZEMODE_UNION:
		return 1;
	case SIZEMODE_FOLDER:
		return 256;
	default:
		return 0;
	}
}

// Memoizes per-folder child weights for one layout pass: the sort comparator
// and split loop ask for the same folder sums repeatedly, and a folder's
// weight is the sum over its whole subtree.
struct WeightCache {
	const TreemapConfig &config;
	int canvasW, canvasH;
	std::unordered_map<const CFolder *, std::vector<si64> > lists;

	WeightCache(const TreemapConfig &cfg, int cw, int ch)
		: config(cfg), canvasW(cw), canvasH(ch) {}

	const std::vector<si64>& Children(CFolder *folder)
	{
		std::unordered_map<const CFolder *, std::vector<si64> >::iterator it = lists.find(folder);
		if (it != lists.end()) return it->second;
		std::vector<si64> &ws = lists[folder];
		ws.resize(folder->cur);
		for (unsigned int i = 0; i < folder->cur; i++)
			ws[i] = Entry(folder, (ui32)i);
		return ws;
	}

	si64 Folder(CFolder *folder)
	{
		const std::vector<si64> &ws = Children(folder);
		si64 sum = 0;
		for (size_t i = 0; i < ws.size(); i++)
			sum += ws[i];
		return sum + FolderConstant(config);
	}

	si64 Entry(CFolder *folder, ui32 index);
};

si64 WeightCache::Entry(CFolder *folder, ui32 index)
{
	if (folder == nullptr) return 0;
	const wchar_t *name = folder->names[index];
	if (name != nullptr && name[0] == L'<' && !config.showFreeSpace) return 0;
	if (name != nullptr && name[0] == L'|' && !config.showUnscanned) return 0;
	if (config.hiddenFilter != nullptr
		&& config.hiddenFilter(config.hiddenContext, folder, index))
		return 0;

	CFolder *child = folder->children[index];
	if (child != nullptr) return Folder(child);
	return FileWeight(folder, index, config);
}

si64 TreemapEngine::GetLayoutWeight(CFolder *folder, ui32 index, const TreemapConfig &config)
{
	if (folder == nullptr) return 0;
	WeightCache cache(config, 1, 1);
	return cache.Entry(folder, index);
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
	WeightCache &cache,
	std::vector<TreemapNode> &outNodes);

static void SizeFolders(
	int x, int y, int w, int h,
	CFolder *folder,
	const int *index, const si64 *weights, int numindices, int depth,
	const TreemapConfig &config,
	int hmin, int vmin,
	WeightCache &cache,
	std::vector<TreemapNode> &outNodes)
{
	if (folder == nullptr || numindices <= 0) return;

	// A lone entry fills the region outright (2.1 lays out directly at a
	// count of one); without this the split clamp below leaves a 1px sliver.
	if (numindices == 1) {
		AddNode(outNodes, folder, index[0],
			depth, (si16)x, (si16)y, (si16)w, (si16)h,
			(folder->children[index[0]] != nullptr ? TREEMAP_FLAG_FOLDER : TREEMAP_FLAG_NONE),
			config);
		if (folder->children[index[0]] != nullptr && w > hmin && h > vmin) {
			ComputeLayoutInternal(x + 3, y + 14, w - 6, h - 17,
				folder->children[index[0]], depth + 1, config, hmin, vmin, cache, outNodes);
		}
		return;
	}

	si64 total = 0;
	for (int i = 0; i < numindices; i++)
		total += weights[i];
	if (total <= 0) return;

	// 2.1 splits off the longest prefix whose weight stays strictly under
	// half of the region, then recurses on both halves.  The list is sorted
	// descending, so the prefix is always at least one item and never all.
	si64 acc = 0;
	int numlist1 = 0;
	while (numlist1 < numindices) {
		si64 wgt = weights[numlist1];
		if (numlist1 > 0 && (acc + wgt) * 2 >= total) break;
		acc += wgt;
		numlist1++;
	}
	if (numlist1 >= numindices) numlist1 = numindices - 1;
	int numlist2 = numindices - numlist1;

	// Vertical cut iff the region's aspect reaches the canvas aspect (2.1's
	// `w * canvasH >= h * canvasW`); bias shifts the ratio as in the original.
	int wbias = 8, hbias = 8;
	if (config.bias > 0) {
		wbias = config.bias + 8;
	} else if (config.bias < 0) {
		hbias = -config.bias + 8;
	}

	int x1, y1, w1, h1;
	int x2, y2, w2, h2;
	int split;

	// At the top level 2.1 compares the canvas' own dimensions; every deeper
	// region is compared against the canvas aspect.
	bool vertical;
	if (w == cache.canvasW && h == cache.canvasH)
		vertical = (si64)cache.canvasW * wbias >= (si64)cache.canvasH * hbias;
	else
		vertical = (si64)w * cache.canvasH * wbias >= (si64)h * cache.canvasW * hbias;

	if (vertical) {
		split = (int)(((si64)w * acc + total / 2) / total);
		if (w > 1) {
			if (split < 1) split = 1;
			if (split > w - 1) split = w - 1;
		}
		x1 = x; y1 = y; w1 = split; h1 = h;
		x2 = x + split; y2 = y; w2 = w - split; h2 = h;
	} else {
		split = (int)(((si64)h * acc + total / 2) / total);
		if (h > 1) {
			if (split < 1) split = 1;
			if (split > h - 1) split = h - 1;
		}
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
		SizeFolders(x1, y1, w1, h1, folder, index, weights, numlist1, depth, config, hmin, vmin, cache, outNodes);
	} else if (numlist1 == 1) {
		AddNode(outNodes, folder, index[0],
			depth, (si16)x1, (si16)y1, (si16)w1, (si16)h1,
			(folder->children[index[0]] != nullptr ? TREEMAP_FLAG_FOLDER : TREEMAP_FLAG_NONE),
			config);
		if (folder->children[index[0]] != nullptr && w1 > hmin && h1 > vmin) {
			ComputeLayoutInternal(x1 + 3, y1 + 14, w1 - 6, h1 - 17,
				folder->children[index[0]], depth + 1, config, hmin, vmin, cache, outNodes);
		}
	} else if (numlist1 > 0) {
		// More items than remaining pixels: one depth-colored slab.
		AddNode(outNodes, folder, (ui32)-1, depth, (si16)x1, (si16)y1, (si16)w1, (si16)h1, TREEMAP_FLAG_NONE, config);
	}

	// Subdivide list2
	if (numlist2 > 1 && w2 > floorW && h2 > floorH) {
		SizeFolders(x2, y2, w2, h2, folder, index + numlist1, weights + numlist1, numlist2, depth, config, hmin, vmin, cache, outNodes);
	} else if (numlist2 == 1) {
		AddNode(outNodes, folder, index[numlist1],
			depth, (si16)x2, (si16)y2, (si16)w2, (si16)h2,
			(folder->children[index[numlist1]] != nullptr ? TREEMAP_FLAG_FOLDER : TREEMAP_FLAG_NONE),
			config);
		if (folder->children[index[numlist1]] != nullptr && w2 > hmin && h2 > vmin) {
			ComputeLayoutInternal(x2 + 3, y2 + 14, w2 - 6, h2 - 17,
				folder->children[index[numlist1]], depth + 1, config, hmin, vmin, cache, outNodes);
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
	WeightCache &cache,
	std::vector<TreemapNode> &outNodes)
{
	if (folder == nullptr || folder->cur == 0 || w <= 0 || h <= 0) return;

	// Hidden entries (the original's Hide command) are excluded up front, so
	// the remaining entries rescale to fill the space.
	const std::vector<si64> &allWeights = cache.Children(folder);
	std::vector<int> indices;
	std::vector<si64> weights;
	indices.reserve(folder->cur);
	weights.reserve(folder->cur);
	for (unsigned int i = 0; i < folder->cur; i++) {
		if (allWeights[i] <= 0)
			continue;
		indices.push_back((int)i);
		weights.push_back(allWeights[i]);
	}
	if (indices.empty()) return;

	// 2.1 orders each folder's entries by KiB weight descending; ties keep
	// the scan (alphabetical) order, which is why equally-sized files lay
	// out in name order.
	std::vector<size_t> order(indices.size());
	for (size_t i = 0; i < order.size(); i++) order[i] = i;
	std::stable_sort(order.begin(), order.end(),
		[folder, &weights, &order](size_t a, size_t b) {
		if (weights[a] != weights[b]) return weights[a] > weights[b];
		const wchar_t *na = folder->names[order[a]];
		const wchar_t *nb = folder->names[order[b]];
		if (na == nullptr || nb == nullptr) return na != nullptr;
		return _wcsicmp(na, nb) < 0;
	});

	std::vector<int> sortedIndices(indices.size());
	std::vector<si64> sortedWeights(indices.size());
	for (size_t i = 0; i < order.size(); i++) {
		sortedIndices[i] = indices[order[i]];
		sortedWeights[i] = weights[order[i]];
	}

	SizeFolders(x, y, w, h, folder, sortedIndices.data(), sortedWeights.data(),
		(int)sortedIndices.size(), depth, config, hmin, vmin, cache, outNodes);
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

	WeightCache cache(config, w, h);
	ComputeLayoutInternal(x, y, w, h, root, startDepth, config, hmin, vmin, cache, outNodes);
}

const TreemapNode* TreemapEngine::HitTestItem(
	const std::vector<TreemapNode> &nodes,
	int px, int py)
{
	const TreemapNode *best = nullptr;

	for (const auto &cur : nodes) {
		if (px > cur.x && py > cur.y && px < cur.x + cur.w && py < cur.y + cur.h) {
			if (cur.IsFolder()) {
				if (px < cur.x + 3 || py < cur.y + 14 || px > cur.x + cur.w - 3 || py > cur.y + cur.h - 3) {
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
