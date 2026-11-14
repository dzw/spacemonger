#include <windows.h>
#include "../PathList.h"

#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static int empty_list_has_zero_count()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";
	CHECK(SM_PathListCount(list) == 0);
	CHECK(!SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"", 10));
	CHECK(SM_PathListCount(list) == 0);
	return 1;
}

static int add_prepends_and_dedupes()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";

	CHECK(SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"C:\\data", 10));
	CHECK(SM_PathListCount(list) == 1);
	CHECK(SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"D:\\movies", 10));
	CHECK(SM_PathListCount(list) == 2);
	CHECK(SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"E:\\", 10));
	CHECK(SM_PathListCount(list) == 3);

	wchar_t item[SM_PATHLIST_BUFSIZE];
	CHECK(SM_PathListGet(list, 0, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"E:\\") == 0);
	CHECK(SM_PathListGet(list, 2, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\data") == 0);
	CHECK(!SM_PathListGet(list, 3, item, SM_PATHLIST_BUFSIZE));

	// Re-adding an existing path moves it to the front without growing.
	CHECK(SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"c:\\DATA", 10));
	CHECK(SM_PathListCount(list) == 3);
	CHECK(SM_PathListGet(list, 0, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\data") == 0);
	return 1;
}

static int add_caps_item_count()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";
	wchar_t item[SM_PATHLIST_BUFSIZE];
	int i;
	wchar_t path[64];

	for (i = 0; i < 8; i++) {
		swprintf(path, 64, L"C:\\dir%d", i);
		SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, path, 4);
	}
	CHECK(SM_PathListCount(list) == 4);
	CHECK(SM_PathListGet(list, 0, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\dir7") == 0);
	CHECK(SM_PathListGet(list, 3, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\dir4") == 0);
	return 1;
}

static int add_respects_character_budget()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";
	wchar_t item[SM_PATHLIST_BUFSIZE];
	wchar_t big[SM_PATHLIST_MAXCHARS + 1];
	int i;
	wchar_t path[64];

	// One path nearly filling the whole budget...
	for (i = 0; i < SM_PATHLIST_MAXCHARS - 12; i++) big[i] = L'a';
	big[SM_PATHLIST_MAXCHARS - 12] = 0;
	CHECK(SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, big, 16));
	// ...then enough smaller ones that the budget must drop the big one.
	for (i = 0; i < 10; i++) {
		swprintf(path, 64, L"C:\\small%d", i);
		SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, path, 16);
	}
	CHECK(SM_PathListCount(list) <= 16);
	CHECK(SM_PathListGet(list, 0, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\small9") == 0);
	CHECK((int)wcslen(list) <= SM_PATHLIST_MAXCHARS);
	return 1;
}

static int remove_at_deletes_only_that_item()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";
	wchar_t item[SM_PATHLIST_BUFSIZE];

	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"C:\\one", 10);
	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"D:\\two", 10);
	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"E:\\three", 10);

	CHECK(SM_PathListRemoveAt(list, SM_PATHLIST_BUFSIZE, 1));
	CHECK(SM_PathListCount(list) == 2);
	CHECK(SM_PathListGet(list, 0, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"E:\\three") == 0);
	CHECK(SM_PathListGet(list, 1, item, SM_PATHLIST_BUFSIZE));
	CHECK(wcscmp(item, L"C:\\one") == 0);

	CHECK(!SM_PathListRemoveAt(list, SM_PATHLIST_BUFSIZE, 5));
	CHECK(!SM_PathListRemoveAt(list, SM_PATHLIST_BUFSIZE, -1));
	CHECK(SM_PathListCount(list) == 2);
	return 1;
}

static int list_round_trips_through_serialization()
{
	wchar_t list[SM_PATHLIST_BUFSIZE] = L"";
	wchar_t copy[SM_PATHLIST_BUFSIZE];
	int i, count;

	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"C:\\Program Files", 10);
	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"F:\\N1T_backup", 10);
	SM_PathListAdd(list, SM_PATHLIST_BUFSIZE, L"\\\\server\\share\\deep\\path", 10);

	// Simulate a persistence round trip (registry REG_SZ / INI value copy).
	SM_PathListCopyChars(copy, list, (int)wcslen(list) + 1);
	count = SM_PathListCount(copy);
	CHECK(count == 3);
	for (i = 0; i < count; i++) {
		wchar_t a[SM_PATHLIST_BUFSIZE], b[SM_PATHLIST_BUFSIZE];
		CHECK(SM_PathListGet(list, i, a, SM_PATHLIST_BUFSIZE));
		CHECK(SM_PathListGet(copy, i, b, SM_PATHLIST_BUFSIZE));
		CHECK(wcscmp(a, b) == 0);
	}
	return 1;
}

int main()
{
	if (!empty_list_has_zero_count()) return 1;
	if (!add_prepends_and_dedupes()) return 1;
	if (!add_caps_item_count()) return 1;
	if (!add_respects_character_budget()) return 1;
	if (!remove_at_deletes_only_that_item()) return 1;
	if (!list_round_trips_through_serialization()) return 1;
	return 0;
}
