/* Keen Dreams (SDL2/Steam Port) Source Code
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

// kdconvert: converts the data files of the DOS shareware release v1.13 to the
// Steam version's formats, which are the ones the game loads.
//
// - The headers, Huffman dictionaries and help texts were linked into
//   KDREAMS.EXE, which is compressed with LZEXE. We unpack it and cut them out.
// - KDREAMS.AUD holds PC speaker and AdLib commands. The Steam version plays
//   recorded samples instead, so we render the sounds.
// - KDREAMS.EGA, KDREAMS.MAP and KDREAMS.CMP are copied unchanged.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "nuked_opl3.h"

// From sounds/jhuff.c
typedef struct
{
	unsigned short bit0,bit1;	// 0-255 is a character, > is a pointer to a node
} huffnode;
extern huffnode nodearray[256];
void CountBytes(unsigned char *start, long length);
void Huffmanize(void);
long HuffCompress(unsigned char *source, long length, unsigned char *dest);

#define SAMPLERATE	44100
#define SOUNDRATE	140		// sound commands per second
#define STEPSAMPLES	(SAMPLERATE / SOUNDRATE)
#define PITRATE		1193182
#define NUMSOUNDS	28
#define NUMSNDCHUNKS	84		// PC, AdLib and (always empty) digitized
#define SOUNDHEADER	6		// uint32 length, uint16 priority
#define ADLIBHEADER	(SOUNDHEADER + 17)	// ... Instrument, block

typedef struct
{
	uint8_t *data;
	size_t size;
} blob;

typedef struct
{
	const char *name;
	size_t size;
	uint32_t crc;
	size_t offset;			// in the unpacked EXE image
} embeddedfile;

// Sizes and checksums as listed by RefKeen.
#define EXECRC		0x9dce0a39
static const embeddedfile embedded[] =
{
	{"EGAHEAD.KDR", 12068, 0xb9d789ee, 0x1cb20},
	{"EGADICT.KDR", 1024, 0xa69af202, 0x29846},
	{"MAPHEAD.KDR", 11824, 0xb2f36c60, 0x1fa50},
	{"MAPDICT.KDR", 1020, 0x9faa7213, 0x29c46},
	{"CONTEXT.KDR", 1283, 0x5a33439d, 0x229e0},
	{"GAMETEXT.KDR", 413, 0xb0df2792, 0x22ef0},
	{"STORY.KDR", 2526, 0xcafc1d15, 0x23090},
	// Only needed for the conversion
	{"AUDIOHHD.KDR", 340, 0x499e0cbf, 0x22880},
	{"AUDIODCT.KDR", 1024, 0x8b6116d7, 0x2a042},
};
#define NUMEMBEDDED	(sizeof(embedded) / sizeof(embedded[0]))
#define NUMWRITTEN	7
#define AUDIOHHD	7
#define AUDIODCT	8

typedef struct
{
	const char *lower, *upper;
	size_t size;
	uint32_t crc;
} gamefile;

static const gamefile copied[] =
{
	{"kdreams.ega", "KDREAMS.EGA", 213045, 0x2dc94687},
	{"kdreams.map", "KDREAMS.MAP", 65673, 0x8dce09af},
	{"kdreams.cmp", "KDREAMS.CMP", 14189, 0x97628ca0},
};
static const gamefile exefile = {"kdreams.exe", "KDREAMS.EXE", 81619, EXECRC};
static const gamefile audfile = {"kdreams.aud", "KDREAMS.AUD", 3498, 0x80ac85e5};

static void Fail(const char *what, const char *name)
{
	fprintf(stderr, "kdconvert: %s: %s\n", name, what);
	exit(1);
}

static void *Alloc(size_t size)
{
	void *p = calloc(1, size);
	if (!p) Fail("out of memory", "error");
	return p;
}

static uint16_t Get16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t Get32(const uint8_t *p) { return Get16(p) | (uint32_t)Get16(p + 2) << 16; }
static void Put16(uint8_t *p, uint16_t v) { p[0] = v & 0xff; p[1] = v >> 8; }
static void Put32(uint8_t *p, uint32_t v) { Put16(p, v & 0xffff); Put16(p + 2, v >> 16); }

static uint32_t Crc32(const uint8_t *p, size_t size)
{
	uint32_t crc = 0xffffffff;
	while (size--)
	{
		crc ^= *p++;
		for (int i = 0; i < 8; ++i)
			crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
	}
	return ~crc;
}

//===========================================================================

// Files

static blob ReadGameFile(const char *dir, const gamefile *f)
{
	char path[4096];
	snprintf(path, sizeof(path), "%s/%s", dir, f->upper);
	FILE *fp = fopen(path, "rb");
	if (!fp)
	{
		snprintf(path, sizeof(path), "%s/%s", dir, f->lower);
		fp = fopen(path, "rb");
	}
	if (!fp) Fail("can't open file", path);

	blob b = {Alloc(f->size + 1), f->size};
	size_t got = fread(b.data, 1, f->size + 1, fp);
	fclose(fp);
	if (got != f->size || Crc32(b.data, got) != f->crc)
		Fail("not the file from the DOS shareware release v1.13, "
			"which is the only one supported", path);
	return b;
}

static void WriteFile(const char *dir, const char *name, const void *data, size_t size)
{
	char path[4096];
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	FILE *fp = fopen(path, "wb");
	if (!fp) Fail("can't create file", path);
	size_t put = fwrite(data, 1, size, fp);
	if (fclose(fp) || put != size) Fail("write error", path);
	printf("%-13s %8zu bytes\n", name, size);
}

//===========================================================================

// LZEXE 0.91 unpacking. The input has passed its checksum, but stay in bounds
// regardless.

typedef struct
{
	const uint8_t *data;
	size_t size, pos;
	unsigned bits;
	int count;
} lzstream;

static uint8_t LZByte(lzstream *s)
{
	if (s->pos >= s->size) Fail("corrupt LZEXE data", "KDREAMS.EXE");
	return s->data[s->pos++];
}

static void LZFill(lzstream *s)
{
	s->bits = LZByte(s);
	s->bits |= LZByte(s) << 8;
	s->count = 16;
}

static int LZBit(lzstream *s)
{
	int bit = s->bits & 1;
	s->bits >>= 1;
	if (--s->count == 0) LZFill(s);
	return bit;
}

static blob UnpackExe(blob exe)
{
	const size_t maxsize = 1 << 20;
	blob out = {Alloc(maxsize), 0};

	if (memcmp(exe.data + 28, "LZ91", 4)) Fail("not packed with LZEXE 0.91", "KDREAMS.EXE");
	size_t header = Get16(exe.data + 8), cs = Get16(exe.data + 22);
	size_t info = (header + cs) * 16;
	if (info + 16 > exe.size) Fail("corrupt LZEXE data", "KDREAMS.EXE");

	lzstream s = {exe.data, exe.size, (header + cs - Get16(exe.data + info + 8)) * 16};
	LZFill(&s);
	for (;;)
	{
		size_t length, distance;
		if (LZBit(&s))
		{
			if (out.size >= maxsize) Fail("corrupt LZEXE data", "KDREAMS.EXE");
			out.data[out.size++] = LZByte(&s);
			continue;
		}
		if (!LZBit(&s))
		{
			length = LZBit(&s) << 1;
			length |= LZBit(&s);
			length += 2;
			distance = 0x100 - LZByte(&s);
		}
		else
		{
			unsigned low = LZByte(&s), high = LZByte(&s);
			distance = 0x2000 - (low | (high & 0xf8) << 5);
			length = (high & 7) + 2;
			if (length == 2)
			{
				length = LZByte(&s);
				if (length == 0) break;		// end of data
				if (length == 1) continue;	// segment change
				length++;
			}
		}
		if (distance > out.size || out.size + length > maxsize)
			Fail("corrupt LZEXE data", "KDREAMS.EXE");
		for (; length; --length, ++out.size)
			out.data[out.size] = out.data[out.size - distance];
	}
	return out;
}

//===========================================================================

// Sounds

// Returns the number of bytes expanded, which can be less than dstsize: some
// sounds have an unused last byte that is not stored completely.
static size_t HuffmanExpand(const uint8_t *src, size_t srcsize, uint8_t *dst,
	size_t dstsize, const uint8_t *dict)
{
	unsigned node = 254;		// the head node
	size_t done = 0;
	for (size_t i = 0; i < srcsize; ++i)
		for (int bit = 0; bit < 8; ++bit)
		{
			if (done == dstsize) return done;
			unsigned code = Get16(dict + node * 4 + ((src[i] >> bit) & 1) * 2);
			if (code < 256)
			{
				dst[done++] = code;
				node = 254;
			}
			else
				node = (code - 256) & 0xff;
		}
	return done;
}

// One byte per step: the speaker's timer divisor / 60, or 0 for silence.
static void RenderPCSound(const uint8_t *cmds, size_t count, int16_t *out)
{
	const int oversample = 16;
	double phase = 0;
	for (size_t i = 0; i < count; ++i)
	{
		double step = cmds[i] ? (double)PITRATE / (cmds[i] * 60) / (SAMPLERATE * oversample) : 0;
		for (int j = 0; j < STEPSAMPLES; ++j)
		{
			int sum = 0;
			for (int k = 0; cmds[i] && k < oversample; ++k)
			{
				sum += phase < 0.5 ? 1 : -1;
				phase += step;
				if (phase >= 1) phase -= 1;
			}
			*out++ = sum * 6000 / oversample;
		}
	}
}

// One byte per step: the low byte of the note frequency, or 0 for note off.
static void RenderAdLibSound(const uint8_t *sound, size_t count, int16_t *out)
{
	static opl3_chip chip;
	static const int inst_regs[10] =	// modifier and carrier of channel 0
		{0x20, 0x23, 0x40, 0x43, 0x60, 0x63, 0x80, 0x83, 0xe0, 0xe3};
	const uint8_t *inst = sound + SOUNDHEADER;
	uint8_t block = ((sound[ADLIBHEADER - 1] & 7) << 2) | 0x20;

	OPL3_Reset(&chip, SAMPLERATE);
	OPL3_WriteReg(&chip, 0x01, 0x20);	// enable waveform selection
	for (int i = 0; i < 10; ++i)
		OPL3_WriteReg(&chip, inst_regs[i], inst[i]);

	for (size_t i = 0; i < count; ++i)
	{
		uint8_t cmd = sound[ADLIBHEADER + i];
		if (cmd)
			OPL3_WriteReg(&chip, 0xa0, cmd);
		OPL3_WriteReg(&chip, 0xb0, cmd ? block : 0);
		for (int j = 0; j < STEPSAMPLES; ++j)
		{
			int16_t buf[2];
			OPL3_GenerateResampled(&chip, buf);
			int v = buf[0] * 3;
			*out++ = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
		}
	}
}

// Returns a sound in the format SD_PlaySound() expects.
static blob ConvertSound(int chunk, blob aud, const uint8_t *head, const uint8_t *dict)
{
	uint32_t start = Get32(head + chunk * 4), end = Get32(head + chunk * 4 + 4);
	// The digitized sounds were cut off the file without updating the offsets,
	// so the end of the last AdLib sound is wrong.
	if (end > aud.size) end = aud.size;
	if (end < start + 4) Fail("corrupt sound data", "KDREAMS.AUD");

	uint32_t size = Get32(aud.data + start);
	int adlib = chunk >= NUMSOUNDS;
	size_t header = adlib ? ADLIBHEADER : SOUNDHEADER;
	if (size < header || size > 65536) Fail("corrupt sound data", "KDREAMS.AUD");
	uint8_t *sound = Alloc(size);
	size = HuffmanExpand(aud.data + start + 4, end - start - 4, sound, size, dict);

	size_t count = Get32(sound);
	if (size < header || count > size - header) Fail("corrupt sound data", "KDREAMS.AUD");
	// The PC speaker versions of CLICKSND and TICKSND are empty, but the game
	// refuses to play those. Their next byte is 0, so use one step of silence.
	if (!count) count = 1;
	size_t samples = count * STEPSAMPLES;
	int16_t *pcm = Alloc(samples * 2);
	if (adlib)
		RenderAdLibSound(sound, count, pcm);
	else
		RenderPCSound(sound + SOUNDHEADER, count, pcm);

	// Avoid a click at the end, without changing the length: the game waits
	// for some sounds, and sounds block others of a lower priority.
	const int fade = SAMPLERATE / 300;
	for (int i = 0; i < fade; ++i)
		pcm[samples - 1 - i] = pcm[samples - 1 - i] * i / fade;

	// The DPCM format decoded by SD_SDL_DecodeSound()
	blob out = {Alloc(SOUNDHEADER + samples * 2), SOUNDHEADER + samples * 2};
	Put32(out.data, samples * 2);
	Put16(out.data + 4, Get16(sound + 4));
	int16_t prev = 0, diff = 0;
	for (size_t i = 0; i < samples; ++i)
	{
		Put16(out.data + SOUNDHEADER + i * 2, (uint16_t)(pcm[i] - prev - diff));
		diff = pcm[i] - prev;
		prev = pcm[i];
	}
	free(pcm);
	free(sound);
	return out;
}

static void ConvertSounds(const char *outdir, blob aud, const uint8_t *head, const uint8_t *dict)
{
	blob sounds[2 * NUMSOUNDS];
	size_t total = 0;
	for (int i = 0; i < 2 * NUMSOUNDS; ++i)
	{
		sounds[i] = ConvertSound(i, aud, head, dict);
		CountBytes(sounds[i].data, sounds[i].size);
		total += sounds[i].size;
	}
	Huffmanize();

	// Codes are at most 24 bits long; HuffCompress() writes a little ahead.
	uint8_t *snd = Alloc(total * 3 + 2 * NUMSOUNDS * 4 + 64);
	uint8_t hhd[(NUMSNDCHUNKS + 1) * 4], dct[1024];
	size_t pos = 0;
	for (int i = 0; i <= NUMSNDCHUNKS; ++i)
	{
		Put32(hhd + i * 4, pos);
		if (i >= 2 * NUMSOUNDS) continue;
		Put32(snd + pos, sounds[i].size);
		pos += 4;
		pos += HuffCompress(sounds[i].data, sounds[i].size, snd + pos);
		free(sounds[i].data);
	}
	for (int i = 0; i < 256; ++i)
	{
		Put16(dct + i * 4, nodearray[i].bit0);
		Put16(dct + i * 4 + 2, nodearray[i].bit1);
	}
	WriteFile(outdir, "KDREAMS.SND", snd, pos);
	WriteFile(outdir, "SOUNDHHD.KDR", hhd, sizeof(hhd));
	WriteFile(outdir, "SOUNDDCT.KDR", dct, sizeof(dct));
	free(snd);
}

//===========================================================================

int main(int argc, char **argv)
{
	if (argc != 3)
	{
		fprintf(stderr, "Usage: kdconvert <dos-dir> <output-dir>\n"
			"Converts the data files of Keen Dreams DOS shareware v1.13.\n");
		return 2;
	}
	const char *dosdir = argv[1], *outdir = argv[2];

	// Check all the input before writing anything.
	blob image = UnpackExe(ReadGameFile(dosdir, &exefile));
	for (size_t i = 0; i < NUMEMBEDDED; ++i)
	{
		const embeddedfile *f = &embedded[i];
		if (f->offset + f->size > image.size || Crc32(image.data + f->offset, f->size) != f->crc)
			Fail("wrong checksum in unpacked KDREAMS.EXE", f->name);
	}
	blob aud = ReadGameFile(dosdir, &audfile);
	blob files[3];
	for (int i = 0; i < 3; ++i)
		files[i] = ReadGameFile(dosdir, &copied[i]);

	struct stat st;
	if (stat(outdir, &st) && mkdir(outdir, 0777))
		Fail("can't create directory", outdir);

	for (int i = 0; i < NUMWRITTEN; ++i)
		WriteFile(outdir, embedded[i].name, image.data + embedded[i].offset, embedded[i].size);
	for (int i = 0; i < 3; ++i)
		WriteFile(outdir, copied[i].upper, files[i].data, files[i].size);
	ConvertSounds(outdir, aud, image.data + embedded[AUDIOHHD].offset,
		image.data + embedded[AUDIODCT].offset);
	return 0;
}
