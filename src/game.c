#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include "winunistd.h"
#include "json.h"

#include "inoue.h"

static const char *
get_opponent(struct json_object_s *game, const char *user)
{
	struct json_value_s *v = json_getpath(game, "otherusers");
	if (!v)
		return "";
	struct json_array_s *others = json_value_as_array(v);
	if (!others)
		return "";
	struct json_object_s *c = json_value_as_object(others->start->value);
	if (!c)
		return "";
	const char *username = json_getstring(c, "username", 0);
	if (username)
		return username;
	return "";
}

static const char *
generate_filename(struct json_object_s *game, const char *format, const char *replayid, const char *user)
{
	static buffer *buf = NULL;
	char tmp[32];
	char fmt[] = "%_";
	if (!buf)
		buf = buffer_new();
	buffer_truncate(buf);
	struct tm ts;
	memset(&ts, 0, sizeof(struct tm));
	const char *rawts = json_getstring(game, "ts", 0);
	if (rawts) {
		if (!parse_ts(&ts, rawts)) {
			logE("failed to parse game timestamp: %s", rawts);
			return NULL;
		}
	}
	for (int i = 0; format[i] != 0; i++) {
		if (format[i] == '%') {
			i++;
			switch(format[i]) {
			case 'Y':
			case 'y':
			case 'm':
			case 'd':
			case 'H':
			case 'M':
			case 'S':
			case 's':
				fmt[1] = format[i];
				strftime(tmp, 32, fmt, &ts);
				buffer_appendstr(buf, tmp);
				break;
			case 'o':
			case 'O':
				strncpy(tmp, get_opponent(game, user), 32);
				for (int j = 0; tmp[j] != 0; j++) {
					if (format[i] == 'o')
						tmp[j] = tolower(tmp[j]);
					else
						tmp[j] = toupper(tmp[j]);
				}
				buffer_appendstr(buf, tmp);
				break;
			case 'u':
				buffer_appendstr(buf, user);
				break;
			case 'U':
				strncpy(tmp, user, 32);
				for (int j = 0; tmp[j] != 0; j++) {
					tmp[j] = toupper(tmp[j]);
				}
				buffer_appendstr(buf, tmp);
				break;
			case 'b':
				{
					double score = json_getdouble(game, "results.stats.score", -1);
					if (score > 0) {
						snprintf(tmp, 32, "%ld", (long)score);
						buffer_appendstr(buf, tmp);
					}
				}
				break;
			case 't':
				{
					double time = json_getdouble(game, "results.stats.finaltime", -1);
					if (time > 0) {
						snprintf(tmp, 32, "%.4f", time/1000.0);
						buffer_appendstr(buf, tmp);
					}
				}
				break;
			case 'T':
				{
					double time = json_getdouble(game, "results.stats.finaltime", -1);
					if (time > 0) {
						int ms = ((int)time) % 1000;
						int s = ((int)time) / 1000;
						int m = s / 60;
						s %= 60;
						snprintf(tmp, 32, "%d'%02d.%03d", m, s, ms);
						buffer_appendstr(buf, tmp);
					}
				}
				break;
			case 'a':
				{
					double alt = json_getdouble(game, "results.stats.zenith.altitude", -1);
					if (alt > 0) {
						snprintf(tmp, 32, "%d", (int)alt);
						buffer_appendstr(buf, tmp);
					}
				}
				break;
			case 'r':
				buffer_appendstr(buf, replayid);
				break;
			case '%':
				buffer_appendchar(buf, '%');
				break;
			default:
				logE("invalid sequence '%%%c' in format", format[i]);
				return NULL;
			}
		} else {
			buffer_appendchar(buf, format[i]);
		}
	}
	return buffer_str(buf);
}

enum dlresult
download_game(struct json_object_s *game, const char *format, const char *user)
{
	static buffer *b = NULL;
	if (!b) b = buffer_new();

	if (!game) {
		logE("empty game?");
		return DL_ERR;
	}

	const char *replayid = json_getstring(game, "replayid", 0);
	if (!replayid) {
		logE("no rID?");
		return DL_ERR;
	}

	struct json_value_s *stub = json_getpath(game, "stub");
	if (stub) {
		if (json_value_is_true(stub)) {
			logI("Replay for game %s is unavailable (pruned)", replayid);
			return DL_GONE;
		}
	}

	const char *filename = generate_filename(game, format, replayid, user);
	if (!filename) {
		logE("failed to generate filename for %s", replayid);
		return DL_ERR;
	}

	if(access(filename, F_OK) != -1 ) {
		logI("Game %s already saved, skipping...", replayid);
		return DL_EXISTS;
	}

	char tempfn[64];
	snprintf(tempfn, sizeof(tempfn), "__%s_%d.tmp", replayid, rand());

	logI("Downloading %s -> %s... ", replayid, filename);
	if (!ensure_dir(filename)) {
		logE("failed to create/find folder for file!");
	}
	FILE *f = fopen(tempfn, "wb");
	if (!f) {
		logS("couldnt open output file");
		return DL_ERR;
	}
	char urlbuf[128];
	snprintf(urlbuf, 128, INOUE_API_BASE "/api/replay/%s", replayid);
	long status;
	if (!http_get(urlbuf, b, &status)) {
		fclose(f);
		unlink(tempfn);
		return DL_ERR;
	}
	if (status != 200) {
		logE("received error %ld from server: %s", status, buffer_str(b));
		fclose(f);
		unlink(tempfn);
		return DL_ERR;
	}
	if (!buffer_save(b, f)) {
		logE("Saving failed!");
		fclose(f);
		unlink(tempfn);
		return DL_ERR;
	}
	total_dl++;
	fclose(f);
	if (rename(tempfn, filename) < 0) {
		logS("failed to move to final name!");
		unlink(tempfn);
		return DL_ERR;
	}
	return DL_OK;
}

int
keycheck(void)
{
	static enum {
		keyIDK, keyOK, keyERR
	} keystate = keyIDK;
	if (keystate == keyOK)
		return 1;
	if (keystate == keyERR)
		return 0;
	if (!apikey) {
		logE("no API key defined! Please DM \"!apikey\" to INOUE_BOT, and add:\n        key yourkey\n    to your inoue.cfg.");
		keystate = keyERR;
		return 0;
	}
	buffer *b = buffer_new();
	long status;
	if (!http_get(INOUE_API_BASE "/api/me", b, &status)) {
		logW("failed to check key vailidity, your connection or api might be down!");
		buffer_free(b);
		sleep(1);
		return 1; // try anyway lol
	}
	if (status != 200) {
		if (status != 500) {
			logE("key is invalid! Please DM \"!apikey\" to INOUE_BOT, and add:\n        key yourkey\n    to your inoue.cfg. Message from server: %s", buffer_str(b));
			keystate = keyERR;
		} else {
			logE("failed to check key vailidity, trying anyway. message from server: %s", buffer_str(b));
			keystate = keyOK;
		}
		buffer_free(b);
		return 0;
	}
	buffer_free(b);
	keystate = keyOK;
	return 1;
}