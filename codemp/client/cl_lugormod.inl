// Lugormod content and server browser. Included by cl_update.cpp to share its
// Windows HTTPS, path and SHA-512 helpers. Only the main thread touches cvars.
#include <future>

namespace Lugormod {
struct Pack {
	const char *file;
	const char *version;
	uint64_t bytes;
	const char *digest;
};

// PK3s may contain executable code. Only ship reviewed hashes in the client;
// the live launcher feed can signal new versions but cannot authorize files.
static const Pack packs[] = {
	{ "Nexilo_Core.pk3", "1.0", 530055340,
	  "1b514f2947092c667f544c7505fecbe7a9bd75ee180cbeec06473b9c0bf1404baa1e5bc97a90294462b41e58fa3ddaae2bfbfbf4a2a8165d3a7b4a34f23dac83" },
	{ "boonta_eve_speedway.pk3", "1.0", 11992749,
	  "995c7d8fd57bf0071226f3bd987a1a4c833a5bb343d3e40c0cb785a3b0264661670b9a4987d59bc63e344101645c8b17577bf26e1abbae6943cf1f0f70199efd" },
	{ "christmas_whoville.pk3", "1.0", 20929523,
	  "ae6f1ca55aef882200156671db8019ffdac1a05304a1e6962e77496f4e6676adb33ed1dfb68f0e19d3b96894b3b89a0f9663e8bdc0e007ec78b556dc3162d758" },
	{ "yavin_temple.pk3", "1.0", 7281522,
	  "7b2271fb06a36eba383f2beec910790e35414a219a07ab06de8786a4eeba7b62dece67e92ccbb8947bbd48d7af98b0b94b2f3dad628b1638eebc6cc04b82d50f" },
	{ "sithcouncilv3.pk3", "3.0", 23589421,
	  "b4e0fa0ee7633c08a1eceebe735aa13cb85d32c157b5af674eb6fd44958d955abb0154433dc18371c265c610404f8b6665d62fb8d5a87cb4de77febebfe8bec9" },
};
static const int count = ARRAY_LEN( packs );
enum State { Missing, Installed, Local, Changed };
struct Result {
	State state[count] = {};
	int added = 0;
	std::string notice;
};
static Result current;
static std::future<Result> job;
static std::future<std::string> tracker;
static std::atomic<bool> cancel;
static std::atomic<int> active, progress;
static bool open, remount, showUpdate, scanning;
static unsigned selected;
static ULONGLONG nextPing;
static int lastProgress = -1;

static std::string ServerInfo( const std::string &text ) {
	std::string line = "Server status unavailable";
	const char *end;
	cJSON *root = cJSON_ParseWithLengthOpts( text.data(), text.size(), &end, 0 );
	const cJSON *info = cJSON_GetObjectItemCaseSensitive( root, "serverInfo" );
	const cJSON *map = cJSON_GetObjectItemCaseSensitive( info, "mapname" );
	const cJSON *limit = cJSON_GetObjectItemCaseSensitive( info, "maxPlayers" );
	const cJSON *players = cJSON_GetObjectItemCaseSensitive( root, "players" );
	int maxPlayers = cJSON_IsNumber( limit ) ? limit->valueint : 0;
	if ( cJSON_IsString( limit ) && strlen( limit->valuestring ) <= 3 )
		maxPlayers = atoi( limit->valuestring );
	if ( cJSON_IsString( map ) && cJSON_IsArray( players ) && maxPlayers > 0 && maxPlayers <= 256 ) {
		std::string name = map->valuestring;
		if ( !name.empty() && name.size() <= 38 && name.find_first_not_of(
			"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-/." ) == std::string::npos )
			line = Update_Format( "%s     /     %d of %d players", name.c_str(), cJSON_GetArraySize( players ), maxPlayers );
	}
	cJSON_Delete( root );
	return line;
}

static std::string Ping() {
	std::string body, error;
	Update_HttpGetText( "https://pt.dogi.us/?ip=play.lugormod.com&port=29070&JSONReload=1",
		256 * 1024, NULL, &body, &error );
	return ServerInfo( body );
}

static bool Matches( const Pack &pack, const std::wstring &file ) {
	uint64_t size;
	uint8_t found[64], expected[64];
	return Update_ParseHex( pack.digest, expected, sizeof( expected ) )
		&& Update_HashFile( file, &size, found ) && size == pack.bytes && !memcmp( found, expected, 64 );
}

static bool Download( const Pack &pack, const std::wstring &dir, const std::wstring &path ) {
	if ( !Update_MakeDirs( dir ) || Update_Exists( path ) )
		return false;
	const std::wstring temp = path + L"." + std::to_wstring( GetCurrentProcessId() ) + L".part";
	HANDLE file = CreateFileW( temp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( file == INVALID_HANDLE_VALUE )
		return false;
	std::string error;
	uint64_t received = 0;
	auto write = [&]( const uint8_t *data, size_t length ) {
		DWORD written = 0;
		if ( cancel || received + length > pack.bytes ||
			!WriteFile( file, data, (DWORD)length, &written, NULL ) || written != length )
			return false;
		received += length;
		progress = (int)( received * 100 / pack.bytes );
		return true;
	};
	std::string url = std::string( "/launcher/downloads/" ) + pack.file;
	int status = Update_HttpGet( "https://nexilo.org" + url, NULL, write, &error );
	if ( status == 404 && !cancel )
		status = Update_HttpGet( "https://lugormod.com" + url, NULL, write, &error );
	CloseHandle( file );
	if ( status == 200 && received == pack.bytes && !cancel && Matches( pack, temp )
		&& !cancel && MoveFileW( temp.c_str(), path.c_str() ) )
		return true;
	DeleteFileW( temp.c_str() );
	return false;
}

// Cache only scan results for the current process. Newly downloaded data
// always goes through Matches before the file can be installed.
static State Scan( int i, const std::wstring &path ) {
	struct Stamp {
		uint64_t bytes, written;
		State state;
	};
	static Stamp cache[count] = {};
	uint64_t bytes, written;
	if ( !Update_Stamp( path, &bytes, &written ) || bytes != packs[i].bytes )
		return Local;
	Stamp &stamp = cache[i];
	if ( stamp.bytes != bytes || stamp.written != written )
		stamp = { bytes, written, Matches( packs[i], path ) ? Installed : Local };
	return stamp.state;
}

static Result Run( const std::wstring &dir, unsigned mask, Result result ) {
	if ( !mask ) {
		std::string body, error;
		if ( Update_HttpGetText( "https://lugormod.com/launcher/downloads.json", 65536, NULL, &body, &error ) == 200 ) {
			const char *end;
			cJSON *list = cJSON_ParseWithLengthOpts( body.data(), body.size(), &end, 0 );
			if ( cJSON_IsArray( list ) ) {
				for ( int i = 0; i < count; ++i ) {
					result.state[i] = Changed;
					for ( const cJSON *item = list->child; item; item = item->next ) {
						const cJSON *file = cJSON_GetObjectItemCaseSensitive( item, "filename" );
						const cJSON *version = cJSON_GetObjectItemCaseSensitive( item, "version" );
						if ( cJSON_IsString( file ) && cJSON_IsString( version )
							&& !strcmp( file->valuestring, packs[i].file ) && !strcmp( version->valuestring, packs[i].version ) )
							result.state[i] = Missing;
					}
				}
			}
			cJSON_Delete( list );
		}
	}
	int failed = 0;
	for ( int i = 0; i < count && !cancel; ++i ) {
		const Pack &pack = packs[i];
		const std::wstring path = Update_Join( dir, pack.file );
		if ( !mask ) {
			if ( Update_Exists( path ) )
				result.state[i] = Scan( i, path );
		} else if ( (mask & (1u << i)) && result.state[i] == Missing ) {
			progress = 0;
			active = i;
			if ( Download( pack, dir, path ) ) {
				result.state[i] = Installed;
				result.added++;
			} else if ( !cancel )
				failed++;
		}
	}
	if ( cancel )
		result.notice = "Cancelled. Completed packs kept.";
	else if ( failed )
		result.notice = "Download or verification failed. Check space and retry.";
	else if ( result.added )
		result.notice = "Installed. Join to load new packs or restart the game.";
	else
		result.notice = "Select packs below. Existing files are kept.";
	return result;
}

static unsigned MissingMask( const Result &result ) {
	unsigned mask = 0;
	for ( int i = 0; i < count; ++i )
		if ( result.state[i] == Missing )
			mask |= 1u << i;
	return mask;
}

static void SelectionStatus() {
	showUpdate = false;
	uint64_t bytes = 0;
	for ( int j = 0; j < count; ++j )
		if ( selected & (1u << j) )
			bytes += packs[j].bytes;
	Cvar_Set( "cl_lugormodStatus", Update_Format( "Selected    %.1f MB", bytes / 1048576.0 ).c_str() );
}

static void Rows() {
	for ( int i = 0; i < count; ++i ) {
		const char *label = scanning ? "Checking..." : current.state[i] == Installed ? "Installed" :
			current.state[i] == Local ? "Local copy" : current.state[i] == Changed ? "Unavailable" :
			(selected & (1u << i)) ? "[x] Selected" : "[  ] Select";
		Cvar_Set( Update_Format( "cl_lugormodRow%d", i ).c_str(), label );
	}
}

static void ClientStatus( updateState_t state, uint64_t done, uint64_t total ) {
	if ( !open || !showUpdate )
		return;
	std::string text;
	switch ( state ) {
	case UPDATE_UP_TO_DATE: text = "LugormodJK is up to date."; break;
	case UPDATE_STAGED: text = "Ready. Click Client update again to restart and install."; break;
	case UPDATE_DOWNLOADING:
		text = Update_Format( "Downloading LugormodJK    %d%%", total ? (int)( done * 100 / total ) : 0 );
		break;
	case UPDATE_DISABLED: text = "Updates disabled for this build. See console."; break;
	case UPDATE_FAILED: text = "Client update failed. See console for details."; break;
	default: text = "Checking for client updates..."; break;
	}
	Cvar_Set( "cl_lugormodStatus", text.c_str() );
}

static void Start( unsigned mask ) {
	std::wstring dir = Update_InstallDir();
	if ( dir.empty() || job.valid() )
		return;
	showUpdate = false;
	cancel = false;
	active = -1;
	lastProgress = -1;
	current.added = 0;
	scanning = !mask;
	if ( scanning )
		current = Result();
	Cvar_Set( "cl_lugormodStatus", mask ? "Starting download..." : "Checking installed packs..." );
	job = std::async( std::launch::async, Run, dir + L"\\LugormodJK", mask, current );
}

static void Command() {
	const char *arg = Cmd_Argv( 1 );
	if ( !strcmp( arg, "close" ) ) {
		open = false;
		return;
	}
	if ( cls.state != CA_DISCONNECTED )
		return;
	if ( !*arg ) {
		Cbuf_ExecuteText( EXEC_APPEND, "ui_openmenu lugormod\n" );
		return;
	}
	if ( !strcmp( arg, "open" ) || !strcmp( arg, "refresh" ) ) {
		open = true;
		nextPing = 0;
		if ( !job.valid() ) {
			if ( !strcmp( arg, "open" ) )
				selected = (1u << count) - 1;
			Start( 0 );
			Rows();
		}
	} else if ( !open ) {
		return;
	} else if ( !strcmp( arg, "cancel" ) ) {
		if ( job.valid() && selected )
			cancel = true;
	} else if ( job.valid() && !scanning ) {
		Cvar_Set( "cl_lugormodStatus", "Wait for the download or cancel it first." );
		return;
	} else if ( !strcmp( arg, "update" ) ) {
		showUpdate = true;
		CL_Update_f();
	} else if ( !strcmp( arg, "join" ) ) {
		if ( remount )
			Cbuf_ExecuteText( EXEC_APPEND, "fs_restart\n" );
		remount = open = false;
		Cbuf_ExecuteText( EXEC_APPEND, "connect play.lugormod.com\n" );
	} else if ( scanning ) {
		return;
	} else if ( !strcmp( arg, "all" ) || !strcmp( arg, "none" ) ) {
		selected = !strcmp( arg, "all" ) ? MissingMask( current ) : 0;
		SelectionStatus();
		Rows();
	} else if ( !strcmp( arg, "install" ) ) {
		if ( selected )
			Start( selected );
		else
			Cvar_Set( "cl_lugormodStatus", "Choose at least one missing pack." );
	} else if ( strlen( arg ) == 1 && *arg >= '1' && *arg < '1' + count ) {
		int i = *arg - '1';
		if ( current.state[i] == Missing ) {
			selected ^= 1u << i;
			SelectionStatus();
		}
		Rows();
	}
}

static void Frame() {
	if ( cls.state != CA_DISCONNECTED )
		open = false;
	if ( tracker.valid() && tracker.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready )
		Cvar_Set( "cl_lugormodServer", tracker.get().c_str() );
	if ( open && !tracker.valid() && GetTickCount64() >= nextPing ) {
		nextPing = GetTickCount64() + 10000;
		tracker = std::async( std::launch::async, Ping );
	}
	if ( !job.valid() )
		return;
	if ( job.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready ) {
		current = job.get();
		remount |= current.added > 0;
		selected &= MissingMask( current );
		if ( scanning && !showUpdate )
			SelectionStatus();
		else if ( !scanning )
			Cvar_Set( "cl_lugormodStatus", current.notice.c_str() );
		scanning = false;
		Rows();
		Com_Printf( "Lugormod: %s\n", current.notice.c_str() );
	} else {
		int i = active, pct = progress;
		if ( i >= 0 && lastProgress != i * 101 + pct ) {
			lastProgress = i * 101 + pct;
			Cvar_Set( "cl_lugormodStatus", Update_Format( "%s    %d%%", packs[i].file, pct ).c_str() );
		}
	}
}

static void Init() {
	Cvar_Get( "cl_lugormodUI", "1", CVAR_ROM );
	Cvar_Get( "cl_lugormodServer", "Looking up server...", CVAR_ROM );
	Cvar_Get( "cl_lugormodStatus", "", CVAR_ROM );
	for ( int i = 0; i < count; ++i )
		Cvar_Get( Update_Format( "cl_lugormodRow%d", i ).c_str(), "", CVAR_ROM );
	Cmd_AddCommand( "lugormod", Command, "Manage Lugormod downloads from the main menu" );
}

static void Shutdown() {
	cancel = true;
	open = false;
	Cmd_RemoveCommand( "lugormod" );
	if ( job.valid() )
		job.get();
	if ( tracker.valid() )
		tracker.get();
}
} // namespace Lugormod
