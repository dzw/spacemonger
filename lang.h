
#ifndef LANG_H
#define LANG_H

struct Lang {
	int toolbar_bitmap_id;
	const wchar_t *about_spacemonger;
	const wchar_t *freeware;
	const wchar_t *warranty;
	const wchar_t *description;
	const wchar_t *maintainer;
	const wchar_t *project_website;
	const wchar_t *report_bug;
	const wchar_t *open_url_failed_format;
	const wchar_t *ok, *cancel;
	const wchar_t *bytes, *kb, *mb, *gb;
	const wchar_t *freespace_format;
	const wchar_t *zoomin, *zoomout, *zoomfull, *run, *del;
	const wchar_t *opendrive, *rescandrive, *showfreespace;
	const wchar_t *percent_format, *size_format;
	const wchar_t *total, *free, *files_total, *folders_total, *files_found, *folders_found;
	char digitpt, digitcomma;
	const wchar_t **densitynames;
	const wchar_t **colornames;
	const wchar_t **monthnames;
	const wchar_t **attribnames;
	const wchar_t *deleting;
	const wchar_t *selectdrive;
	const wchar_t *scanning;
	const wchar_t *settings;
	const wchar_t *layout, *density, *bias, *horz, *equal, *vert;
	const wchar_t *displaycolors, *files, *folders;
	const wchar_t *tooltips, *shownametips, *showinfotips, *delay, *msec;
	const wchar_t *fullpath, *filename, *smallicon, *icon, *datetime, *filesize, *attrib;
	const wchar_t *miscoptions;
	const wchar_t *autorescan, *disabledelete, *animatedzoom, *savepos;
	const wchar_t *showrolloverbox;
	const wchar_t *properties;
	const wchar_t *scan_failed_format, *scan_partial_format, *scan_partial_notice_format;
	const wchar_t *scan_partial_button_format, *scan_details_title;
	const wchar_t *scan_details_summary_format, *scan_details_copy, *scan_unavailable;
	const wchar_t *mapdrive, *disconnectdrive;
	const wchar_t *emergency_title, *emergency_message, *emergency_title_suffix;
	const wchar_t *cmdline_error_format;
	const wchar_t *usage_title, *usage_text;
	const wchar_t *scan_path_error_format;
	const wchar_t *sidebar_drives, *sidebar_foldertree, *sidebar_favorites, *sidebar_recent;
	const wchar_t *favorites_add, *favorites_remove, *recent_remove;
	const wchar_t *zoomcontainer, *zoomback, *zoomforward;
	const wchar_t *opencontainer, *opennotepad, *hide, *copymove;
	const wchar_t *scanfolder, *copynames;
	const wchar_t *copymove_prompt;
	const wchar_t *tip_cursor, *tip_zoomregion, *tip_deferred, *tip_zoomout;
	const wchar_t *tip_zoomfull, *tip_zoomin;
	const wchar_t *tip_down, *tip_refresh, *tip_unscanned, *tip_freespace;
	const wchar_t *map_physical, *map_logical, *map_union, *map_log, *map_folder;
	const wchar_t *drive_not_ready_format, *scan_failed_path_format;
	const wchar_t *deleteperm;
	const wchar_t *location;
	const wchar_t *open_in_spacemonger_ai;
	const wchar_t *explorer_menu_option;
	const wchar_t *savesnapshot, *opensnapshot, *snapshot_filter;
	const wchar_t *snapshot_save_error_format, *snapshot_open_error_format;
};

struct LangEntry {
	const char *abbrev;
	const wchar_t *name;
	Lang *text;
};

extern Lang *CurLang;		// Current language

extern Lang LangUs;			// English (US)
extern Lang LangUk;			// English (UK/Aust.)
extern Lang LangFr;			// Français (Nationale)

extern LangEntry Langs[];	// List of languages

#endif
