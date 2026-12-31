// TaystJK-compatible HTTP pak downloads (mvhttp / mvhttpurl).
// Poll the socket on the client thread so all FS and cvar calls stay there.
#ifdef _MSC_VER
#include <malloc.h>
#endif
#include <mongoose.h>
#include "client.h"
#include <limits.h>

namespace {
struct Transfer {
	mg_mgr manager;
	char url[MAX_STRING_CHARS * 2];
	char authority[MAX_STRING_CHARS];
	int lastProgress;
	const char *error;
	bool active;
	bool complete;
} dl;

bool Decimal(const char *s, size_t length, int limit, int &value) {
	value = 0;
	if (!length)
		return false;
	for (size_t i = 0; i < length; ++i) {
		int digit = s[i] - '0';
		if (digit < 0 || digit > 9 || value > (limit - digit) / 10)
			return false;
		value = value * 10 + digit;
	}
	return value > 0;
}

bool ValidBase(const char *url) {
	if (Q_stricmpn(url, "http://", 7) || strlen(url) >= sizeof(clc.httpBase))
		return false;
	const char *host = url + 7;
	size_t n = strspn(host, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-");
	if (!n || host[0] == '.' || host[n-1] == '.')
		return false;
	const char *path = host + n;
	if (*path == ':') {
		int port;
		size_t digits = strspn(++path, "0123456789");
		if (!Decimal(path, digits, 65535, port))
			return false;
		path += digits;
	}
	if (*path && *path != '/')
		return false;
	return !strstr(path, "..") && !path[strspn(path,
		"/abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~")];
}

void Receive(mg_connection *c) {
	mg_iobuf &io = c->recv;
	if (!clc.downloadSize) {
		mg_http_message msg = {};
		int header = mg_http_parse((char *)io.buf, io.len, &msg);
		if (!header && io.len < 16384)
			return;
		if (header <= 0 || header > 16384 || mg_vcmp(&msg.uri, "200")) {
			dl.error = "invalid HTTP response or status";
			return;
		}
		const mg_str *size = mg_http_get_header(&msg, "Content-Length");
		if (!size || mg_http_get_header(&msg, "Transfer-Encoding") ||
			!Decimal(size->ptr, size->len, INT_MAX, clc.downloadSize)) {
			dl.error = "invalid HTTP content length";
			return;
		}
		mg_iobuf_del(&io, 0, header);
		Cvar_Set("cl_downloadSize", va("%d", clc.downloadSize));
	}
	if (io.len > (size_t)(clc.downloadSize - clc.downloadCount)) {
		dl.error = "excess HTTP data";
		return;
	}
	if (io.len && FS_Write(io.buf, (int)io.len, clc.download) != (int)io.len) {
		dl.error = "failed to write temporary pak";
		return;
	}
	clc.downloadCount += (int)io.len;
	io.len = 0;
	dl.lastProgress = cls.realtime;
	dl.complete = clc.downloadCount == clc.downloadSize;
}

void Event(mg_connection *c, int event, void *) {
	if (!dl.active || dl.error || dl.complete)
		return;
	switch (event) {
	case MG_EV_CONNECT:
		mg_printf(c, "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
			mg_url_uri(dl.url), dl.authority);
		break;
	case MG_EV_READ:
		Receive(c);
		break;
	case MG_EV_ERROR:
	case MG_EV_CLOSE:
		dl.error = "connection failed or ended early";
		break;
	}
}
}

// Called only for an infoResponse from the address being connected to.
void CL_ReadDownloadServer(const char *info) {
	clc.httpBase[0] = 0;
	const char *text = Info_ValueForKey(info, "mvhttp");
	int port;
	if (clc.serverAddress.type == NA_IP && Decimal(text, strlen(text), 65535, port)) {
		const byte *ip = clc.serverAddress.ip;
		Com_sprintf(clc.httpBase, sizeof(clc.httpBase), "http://%d.%d.%d.%d:%d",
			ip[0], ip[1], ip[2], ip[3], port);
		return;
	}
	const char *base = Info_ValueForKey(info, "mvhttpurl");
	if (ValidBase(base)) {
		Q_strncpyz(clc.httpBase, base, sizeof(clc.httpBase));
		size_t len = strlen(clc.httpBase);
		while (len && clc.httpBase[len-1] == '/')
			clc.httpBase[--len] = 0;
	}
}

bool CL_HTTPActive(void) {
	return dl.active;
}

void CL_HTTPStop(void) {
	if (!dl.active)
		return;
	dl.active = false;
	mg_mgr_free(&dl.manager);
	if (clc.download) {
		FS_FCloseFile(clc.download);
		clc.download = 0;
	}
}

void CL_HTTPStart(void) {
	const char *remote = Cvar_VariableString("cl_downloadName");
	if (dl.active || !*remote || strlen(clc.httpBase) + strlen(remote) + 2 > sizeof(dl.url))
		Com_Error(ERR_DROP, "Invalid HTTP download request");
	dl = {};
	Com_sprintf(dl.url, sizeof(dl.url), "%s/%s", clc.httpBase, remote);
	Q_strncpyz(dl.authority, clc.httpBase + 7, sizeof(dl.authority));
	dl.authority[strcspn(dl.authority, "/")] = 0;
	clc.download = FS_SV_FOpenFileWrite(clc.downloadTempName);
	if (!clc.download)
		Com_Error(ERR_DROP, "Could not create %s", clc.downloadTempName);
	Com_Printf("HTTP download: %s\n", dl.url);
	mg_mgr_init(&dl.manager);
	dl.active = true;
	dl.lastProgress = cls.realtime;
	if (!mg_connect(&dl.manager, dl.url, Event, nullptr))
		dl.error = "connection failed";
}

void CL_HTTPFrame(void) {
	if (!dl.active)
		return;
	if (!cl_allowDownload->integer)
		Com_Error(ERR_DROP, "Downloads disabled");
	// Drain available data without blocking a frame on network I/O.
	int previous = clc.downloadCount;
	for (int i = 0; i < 16 && !dl.error && !dl.complete; ++i) {
		int before = clc.downloadCount;
		mg_mgr_poll(&dl.manager, 0);
		if (before == clc.downloadCount)
			break;
	}
	if (clc.downloadCount != previous)
		Cvar_Set("cl_downloadCount", va("%d", clc.downloadCount));
	if (!dl.complete && !dl.error && cls.realtime - dl.lastProgress > 15000)
		dl.error = "HTTP timeout";
	if (!dl.complete && !dl.error)
		return;

	// Finish outside the event callback. CL_NextDownload can restart the FS
	// or start another transfer immediately.
	CL_HTTPStop();
	char *temp = FS_BuildOSPath(Cvar_VariableString("fs_homepath"), clc.downloadTempName, "");
	temp[strlen(temp)-1] = 0;
	if (!dl.error && !FS_CompareZipChecksum(temp, Cvar_VariableString("cl_downloadName")))
		dl.error = "incorrect pak checksum";
	if (dl.error) {
		FS_Remove(temp);
		if (!clc.udpDownloads)
			Com_Error(ERR_DROP, "HTTP download failed for %s: %s", clc.downloadName, dl.error);
		Com_Printf("HTTP download failed (%s), retrying via UDP\n", dl.error);
		clc.httpBase[0] = 0;
		CL_BeginDownloadConfirm();
		return;
	}
	// Like the UDP path, install only a validated .pk3 through the pak rename path.
	FS_SV_Rename(clc.downloadTempName, clc.downloadName, qfalse);
	if (!FS_SV_FileExists(clc.downloadName))
		Com_Error(ERR_DROP, "Failed to install %s", clc.downloadName);
	clc.downloadSize = 0; // Already checked before rename.
	CL_NextDownload();
}
