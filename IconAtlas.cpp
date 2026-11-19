#include <windows.h>
#include <wincodec.h>
#include <objbase.h>

#include <string>
#include <vector>

#include "IconAtlas.h"
#include "resource.h"

namespace {

template <class T>
void SafeRelease(T **pp)
{
	if (*pp != NULL) {
		(*pp)->Release();
		*pp = NULL;
	}
}

wchar_t LowerW(wchar_t c)
{
	if (c >= L'A' && c <= L'Z') return (wchar_t)(c + (L'a' - L'A'));
	return c;
}

// Classic shell-style glob: '*' any run, '?' one character, case-insensitive.
bool WildcardMatch(const wchar_t *pattern, const wchar_t *text)
{
	const wchar_t *star = NULL;
	const wchar_t *retry = NULL;
	while (*text != 0) {
		if (*pattern == L'*') {
			star = pattern++;
			retry = text;
		}
		else if (*pattern == L'?' || LowerW(*pattern) == LowerW(*text)) {
			pattern++;
			text++;
		}
		else if (star != NULL) {
			pattern = star + 1;
			text = ++retry;
		}
		else {
			return false;
		}
	}
	while (*pattern == L'*') pattern++;
	return *pattern == 0;
}

} // namespace

IconAtlas::IconAtlas()
	: m_atlasDc(NULL), m_atlasBitmap(NULL), m_atlasBits(NULL),
	  m_atlasWidth(0), m_atlasHeight(0)
{
}

IconAtlas::~IconAtlas()
{
	for (size_t s = 0; s < m_cache.size(); ++s) {
		for (int i = 0; i < 113; ++i) {
			if (m_cache[s].dc[i] != NULL) DeleteDC(m_cache[s].dc[i]);
			if (m_cache[s].bitmap[i] != NULL) DeleteObject(m_cache[s].bitmap[i]);
		}
	}
	m_cache.clear();
	if (m_atlasDc != NULL) DeleteDC(m_atlasDc);
	if (m_atlasBitmap != NULL) DeleteObject(m_atlasBitmap);
}

BOOL IconAtlas::EnsureLoaded()
{
	if (m_atlasDc != NULL) return TRUE;
	return LoadResources();
}

BOOL IconAtlas::LoadResources()
{
	HINSTANCE inst = ::GetModuleHandleW(NULL);

	HRSRC atlasRes = ::FindResourceW(inst, MAKEINTRESOURCEW(IDR_ICON_ATLAS), RT_RCDATA);
	if (atlasRes == NULL) return FALSE;
	HGLOBAL atlasData = ::LoadResource(inst, atlasRes);
	if (atlasData == NULL) return FALSE;
	const void *atlasBytes = ::LockResource(atlasData);
	DWORD atlasSize = ::SizeofResource(inst, atlasRes);
	if (atlasBytes == NULL || atlasSize == 0) return FALSE;

	if (!LoadAtlas(atlasBytes, atlasSize)) return FALSE;

	HRSRC classRes = ::FindResourceW(inst, MAKEINTRESOURCEW(IDR_ICON_CLASSIFY), RT_RCDATA);
	if (classRes != NULL) {
		HGLOBAL classData = ::LoadResource(inst, classRes);
		const char *classBytes = classData != NULL ? (const char *)::LockResource(classData) : NULL;
		DWORD classSize = ::SizeofResource(inst, classRes);
		if (classBytes != NULL && classSize != 0) LoadClassify(classBytes, classSize);
	}
	return TRUE;
}

BOOL IconAtlas::LoadAtlas(const void *data, DWORD size)
{
	HRESULT init = ::CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	bool uninit = SUCCEEDED(init);
	if (FAILED(init) && init != RPC_E_CHANGED_MODE) return FALSE;

	IWICImagingFactory *factory = NULL;
	IWICStream *stream = NULL;
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICFormatConverter *converter = NULL;
	bool ok = false;

	HRESULT hr = ::CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
		IID_IWICImagingFactory, (void **)&factory);
	if (SUCCEEDED(hr)) hr = factory->CreateStream(&stream);
	if (SUCCEEDED(hr)) hr = stream->InitializeFromMemory((BYTE *)const_cast<void *>(data), size);
	if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromStream(stream, NULL,
		WICDecodeMetadataCacheOnDemand, &decoder);
	if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
	if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&converter);
	if (SUCCEEDED(hr)) hr = converter->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
		WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);

	UINT w = 0, h = 0;
	if (SUCCEEDED(hr)) hr = frame->GetSize(&w, &h);
	if (SUCCEEDED(hr) && w > 0 && h > 0) {
		BITMAPINFO bmi;
		memset(&bmi, 0, sizeof(bmi));
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = (LONG)w;
		bmi.bmiHeader.biHeight = -(LONG)h;
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;

		void *bits = NULL;
		HBITMAP bitmap = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
		if (bitmap != NULL && bits != NULL) {
			UINT stride = w * 4;
			HRESULT copy = converter->CopyPixels(NULL, stride, stride * h, (BYTE *)bits);
			if (SUCCEEDED(copy)) {
				HDC dc = ::CreateCompatibleDC(NULL);
				if (dc != NULL) {
					m_atlasBitmap = bitmap;
					m_atlasDc = dc;
					m_atlasBits = (BYTE *)bits;
					m_atlasWidth = (int)w;
					m_atlasHeight = (int)h;
					::SelectObject(dc, bitmap);
					ok = true;
				}
			}
			if (!ok) ::DeleteObject(bitmap);
		}
	}

	SafeRelease(&converter);
	SafeRelease(&frame);
	SafeRelease(&decoder);
	SafeRelease(&stream);
	SafeRelease(&factory);
	if (uninit) ::CoUninitialize();
	return ok ? TRUE : FALSE;
}

void IconAtlas::LoadClassify(const char *text, DWORD size)
{
	size_t lineStart = 0;
	for (DWORD i = 0; i <= size; ++i) {
		if (i != size && text[i] != '\n') continue;
		size_t lineEnd = i;
		while (lineEnd > lineStart && text[lineEnd - 1] == '\r') lineEnd--;
		size_t p = lineStart;
		while (p < lineEnd && (text[p] == ' ' || text[p] == '\t')) p++;
		if (p < lineEnd && text[p] != '#') {
			size_t colon = p;
			while (colon < lineEnd && text[colon] != ':') colon++;
			if (colon < lineEnd) {
				int icon = 0;
				size_t q = colon + 1;
				while (q < lineEnd && (text[q] == ' ' || text[q] == '\t')) q++;
				while (q < lineEnd && text[q] >= '0' && text[q] <= '9') {
					icon = icon * 10 + (text[q] - '0');
					q++;
				}
				if (icon > 0 && icon <= 112) {
					std::wstring pattern;
					for (size_t k = p; k < colon; ++k)
						pattern.push_back((wchar_t)(unsigned char)text[k]);
					while (!pattern.empty() && (pattern.back() == L' ' || pattern.back() == L'\t'))
						pattern.pop_back();
					if (!pattern.empty()) {
						Rule rule;
						rule.pattern = pattern;
						rule.icon = icon;
						m_rules.push_back(rule);
					}
				}
			}
		}
		lineStart = i + 1;
	}
}

int IconAtlas::Classify(const wchar_t *name, BOOL isFolder) const
{
	if (isFolder) return 1;
	if (name == NULL) return 3;
	for (size_t i = 0; i < m_rules.size(); ++i) {
		if (WildcardMatch(m_rules[i].pattern.c_str(), name))
			return m_rules[i].icon;
	}
	return 3;
}

HDC IconAtlas::ScaledIcon(int iconIndex, int size)
{
	ScaledCache *cache = NULL;
	for (size_t i = 0; i < m_cache.size(); ++i) {
		if (m_cache[i].size == size) { cache = &m_cache[i]; break; }
	}
	if (cache == NULL) {
		ScaledCache fresh;
		fresh.size = size;
		memset(fresh.dc, 0, sizeof(fresh.dc));
		memset(fresh.bitmap, 0, sizeof(fresh.bitmap));
		m_cache.push_back(fresh);
		cache = &m_cache.back();
	}
	if (cache->dc[iconIndex] != NULL) return cache->dc[iconIndex];

	const int cell = m_atlasWidth / 8;
	const int col = (iconIndex - 1) % 8;
	const int row = (iconIndex - 1) / 8;
	const BYTE *src = m_atlasBits + (row * cell) * (m_atlasWidth * 4) + col * cell * 4;

	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = size;
	bmi.bmiHeader.biHeight = -size;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void *bits = NULL;
	HBITMAP bitmap = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (bitmap == NULL || bits == NULL) {
		if (bitmap != NULL) ::DeleteObject(bitmap);
		return NULL;
	}

	BYTE *dst = (BYTE *)bits;
	const int srcStride = m_atlasWidth * 4;
	const bool nearest = (size % cell) == 0;
	for (int dy = 0; dy < size; ++dy) {
		BYTE *out = dst + dy * size * 4;
		if (nearest) {
			const BYTE *in = src + (dy * cell / size) * srcStride;
			for (int dx = 0; dx < size; ++dx) {
				const BYTE *px = in + (dx * cell / size) * 4;
				out[dx * 4 + 0] = px[0];
				out[dx * 4 + 1] = px[1];
				out[dx * 4 + 2] = px[2];
				out[dx * 4 + 3] = px[3];
			}
		}
		else {
			const double fy = ((dy + 0.5) * cell / size) - 0.5;
			int y0 = (int)fy; if (y0 < 0) y0 = 0; if (y0 > cell - 1) y0 = cell - 1;
			int y1 = y0 + 1; if (y1 > cell - 1) y1 = cell - 1;
			const double wy = fy - y0;
			for (int dx = 0; dx < size; ++dx) {
				const double fx = ((dx + 0.5) * cell / size) - 0.5;
				int x0 = (int)fx; if (x0 < 0) x0 = 0; if (x0 > cell - 1) x0 = cell - 1;
				int x1 = x0 + 1; if (x1 > cell - 1) x1 = cell - 1;
				const double wx = fx - x0;
				const BYTE *p00 = src + (y0 * cell + x0) * 4;
				const BYTE *p10 = src + (y0 * cell + x1) * 4;
				const BYTE *p01 = src + (y1 * cell + x0) * 4;
				const BYTE *p11 = src + (y1 * cell + x1) * 4;
				for (int ch = 0; ch < 4; ++ch) {
					double v = p00[ch] * (1 - wx) * (1 - wy)
						+ p10[ch] * wx * (1 - wy)
						+ p01[ch] * (1 - wx) * wy
						+ p11[ch] * wx * wy;
					int iv = (int)(v + 0.5);
					out[dx * 4 + ch] = (BYTE)(iv < 0 ? 0 : iv > 255 ? 255 : iv);
				}
			}
		}
	}

	HDC dc = ::CreateCompatibleDC(NULL);
	if (dc == NULL) {
		::DeleteObject(bitmap);
		return NULL;
	}
	::SelectObject(dc, bitmap);
	cache->dc[iconIndex] = dc;
	cache->bitmap[iconIndex] = bitmap;
	return dc;
}

void IconAtlas::Draw(HDC hdc, int iconIndex, int x, int y, int size)
{
	if (m_atlasDc == NULL || iconIndex < 1 || iconIndex > 112 || size <= 0) return;

	HDC src = ScaledIcon(iconIndex, size);
	if (src == NULL) return;

	BLENDFUNCTION blend;
	blend.BlendOp = AC_SRC_OVER;
	blend.BlendFlags = 0;
	blend.SourceConstantAlpha = 255;
	blend.AlphaFormat = AC_SRC_ALPHA;
	::AlphaBlend(hdc, x, y, size, size, src, 0, 0, size, size, blend);
}
