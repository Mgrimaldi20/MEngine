#include <stdio.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <stdint.h>
#include "common/common.h"
#include "math/geometry.h"
#include "world.h"

#define WLD_VERSION 1
#define WLD_MAGIC "WLD1"
#define AREA_MAGIC "AREA"
#define WLD_CHUNK_SIZE 256

/*
* Functn: ReadExactBytes
* Reads a specified number of bytes from a file into a buffer, with byte size (1)
* 
*	file: The file to read from
*	out: The buffer to read the bytes into
*	num: The number of bytes to read
* 
* Returns: true if the exact number of bytes were read, else false
*/
static bool ReadExactBytes(FILE *file, void *out, size_t num)
{
	return(fread(out, 1, num, file) == num);
}

static bool ReadChunkBytes(FILE *file, void *out, size_t size, size_t *remaining)
{
	if (size > *remaining)
		return false;

	if (fread(out, 1, size, file) != size)
		return false;

	*remaining -= size;
	return true;
}

static void FreeChunk(worldchunk_t *chunk)
{
	if (!chunk)
		return;

	if (chunk->sectors)
	{
		for (unsigned int i=0; i<chunk->header.sectorcount; i++)
		{
			if (chunk->sectors[i].points)
				MemCache_Free(chunk->sectors[i].points);

			if (chunk->sectors[i].indices)
				MemCache_Free(chunk->sectors[i].indices);
		}

		MemCache_Free(chunk->sectors);
	}

	if (chunk->entities)
		MemCache_Free(chunk->entities);

	MemCache_Free(chunk);
}

/*
* Functn: World_Load
* Loads a .wld file from disk and returns a pointer to a new world_t structure.
* This function only loads the world metadata, everything else is loaded on demand
* 
*	filename: The full path to the .wld file to load
* 
* Returns: A pointer to a new world_t structure, or NULL if the file could not be loaded
*/
world_t *World_Load(const char *filename)
{
	unsigned int i = 0;

	FILE *file = fopen(filename, "rb");
	if (!file)
	{
		Log_Writef(LOG_ERROR, "Failed to open world file: %s", filename);
		return(NULL);
	}

	world_t *world = MemCache_Alloc(sizeof(*world));
	if (!world)
	{
		Log_Write(LOG_ERROR, "Failed to allocate memory for world_t structure");
		goto error;
	}

	memset(world, 0, sizeof(*world));

	if (!ReadExactBytes(file, &world->header, sizeof(world->header)) ||
		memcmp(world->header.magic, WLD_MAGIC, WLD_MAGIC_LEN) != 0 ||
		world->header.version != WLD_VERSION)
	{
		Log_Writef(LOG_ERROR, "Failed to read world header file record for file %s | world: [%s, %d] def: [%s, %d]",
			filename,
			world->header.magic,
			world->header.version,
			WLD_MAGIC,
			WLD_VERSION
		);

		goto error;
	}

	world->areas = MemCache_Alloc(sizeof(*world->areas) * world->header.areacount);
	if (!world->areas)
	{
		Log_Write(LOG_ERROR, "Failed to allocate memory for area array");
		goto error;
	}

	memset(world->areas, 0, sizeof(*world->areas) * world->header.areacount);

	for (i=0; i<world->header.areacount; i++)
	{
		areaheader_t *area = &world->areas[i];
		if (!ReadExactBytes(file, area->magic, sizeof(area->magic)) ||
			memcmp(area->magic, AREA_MAGIC, WLD_MAGIC_LEN) != 0)
		{
			Log_Writef(LOG_ERROR, "Failed to read area header file record for area %d in world %s", i, filename);
			goto error;
		}

		if (!ReadExactBytes(file, &area->areanamelen, sizeof(area->areanamelen)))
		{
			Log_Writef(LOG_ERROR, "Failed to read area name length for area %d in world %s", i, filename);
			goto error;
		}

		area->areaname = MemCache_Alloc(area->areanamelen + 1);
		if (!area->areaname)
		{
			Log_Writef(LOG_ERROR, "Failed to allocate memory for area name in area %d in world %s", i, filename);
			goto error;
		}

		memset(area->areaname, 0, area->areanamelen + 1);

		if (!ReadExactBytes(file, area->areaname, area->areanamelen))
		{
			Log_Writef(LOG_ERROR, "Failed to read area name for area %d in world %s", i, filename);
			goto error;
		}

		area->areaname[area->areanamelen] = '\0';

		if (!ReadExactBytes(file, &area->chunkcount, sizeof(area->chunkcount)))
		{
			Log_Writef(LOG_ERROR, "Failed to read chunk count for area %d (%s) in world %s", i, area->areaname, filename);
			goto error;
		}

		area->chunks = MemCache_Alloc(sizeof(*area->chunks) * area->chunkcount);
		if (!area->chunks)
		{
			Log_Writef(LOG_ERROR, "Failed to allocate memory for chunk array in area %d (%s) in world %s", i, area->areaname, filename);
			goto error;
		}

		memset(area->chunks, 0, sizeof(*area->chunks) * area->chunkcount);

		if (!ReadExactBytes(file, area->chunks, sizeof(*area->chunks) * area->chunkcount))
		{
			Log_Writef(LOG_ERROR, "Failed to read chunk data for area %d (%s) in world %s", i, area->areaname, filename);
			goto error;
		}

		area->loadedchunks = NULL;

		if (area->chunkcount)
		{
			area->loadedchunks = MemCache_Alloc(sizeof(*area->loadedchunks) * area->chunkcount);

			if (!area->loadedchunks)
			{
				Log_Write(LOG_ERROR, "Failed to allocate loaded chunk array");
				goto error;
			}

			memset(area->loadedchunks, 0, sizeof(*area->loadedchunks) * area->chunkcount);
		}
	}

	world->filehandle = file;
	return(world);

error:
	if (world && world->areas)
	{
		for (unsigned int j=0; j<world->header.areacount; j++)
		{
			areaheader_t *area = &world->areas[j];

			if (area->areaname)
				MemCache_Free(area->areaname);

			if (area->chunks)
				MemCache_Free(area->chunks);

			if (area->loadedchunks)
				MemCache_Free(area->loadedchunks);
		}

		MemCache_Free(world->areas);
	}

	if (world)
		MemCache_Free(world);

	if (file)
	{
		fclose(file);
		file = NULL;
	}

	return(NULL);
}

/*
* Functn: World_Unload
* Unloads a world_t structure and frees all memory associated with it
* 
*	world: A pointer to the world_t structure to unload
*/
void World_Unload(world_t *world)
{
	if (!world)
		return;

	for (unsigned int i=0; i<world->header.areacount; i++)
	{
		areaheader_t *area = &world->areas[i];

		for (unsigned int j = 0; j < area->chunkcount; j++)
			World_UnloadChunk(world, i, j);

		if (area->loadedchunks)
			MemCache_Free(area->loadedchunks);

		if (area->areaname)
			MemCache_Free(area->areaname);

		if (area->chunks)
			MemCache_Free(area->chunks);
	}

	if (world->areas)
		MemCache_Free(world->areas);

	if (world->filehandle)
		fclose((FILE *)world->filehandle);

	MemCache_Free(world);
}

worldchunk_t *World_LoadChunk(world_t *world, unsigned int area, unsigned int chunk)
{
	if (!world || !world->filehandle ||
		area >= world->header.areacount)
		return(NULL);

	areaheader_t *areadata = &world->areas[area];

	if (chunk >= areadata->chunkcount)
		return(NULL);

	if (areadata->loadedchunks[chunk])
		return(areadata->loadedchunks[chunk]);

	chunkref_t *ref = &areadata->chunks[chunk];

	if (ref->offset > LONG_MAX)
		return(NULL);

	FILE *file = (FILE *)world->filehandle;

	if (fseek(file, (long)ref->offset, SEEK_SET) != 0)
		return(NULL);

	worldchunk_t *data = MemCache_Alloc(sizeof(*data));

	if (!data)
		return(NULL);

	memset(data, 0, sizeof(*data));

	size_t remaining = ref->size;

	if (!ReadChunkBytes(file, &data->header, sizeof(data->header), &remaining))
		goto error;

	if (data->header.sectorcount)
	{
		if (data->header.sectorcount > SIZE_MAX / sizeof(*data->sectors))
			goto error;

		data->sectors = MemCache_Alloc(sizeof(*data->sectors) * data->header.sectorcount);

		if (!data->sectors)
			goto error;

		memset(data->sectors, 0, sizeof(*data->sectors) * data->header.sectorcount);
	}

	for (unsigned int i=0; i<data->header.sectorcount; i++)
	{
		worldsector_t *sector = &data->sectors[i];

		if (!ReadChunkBytes(file, &sector->pointscount, sizeof(sector->pointscount), &remaining))
			goto error;

		if (sector->pointscount)
		{
			if (sector->pointscount > SIZE_MAX / sizeof(*sector->points))
				goto error;

			size_t pointbytes = sizeof(*sector->points) * sector->pointscount;
			sector->points = MemCache_Alloc(pointbytes);

			if (!sector->points)
				goto error;

			if (!ReadChunkBytes(file, sector->points, pointbytes, &remaining))
				goto error;
		}

		if (!ReadChunkBytes(file, &sector->textureid, sizeof(sector->textureid), &remaining))
			goto error;

		if (!ReadChunkBytes(file, &sector->flags, sizeof(sector->flags), &remaining))
			goto error;

		if (sector->pointscount < 3)
			goto error;

		size_t indexcapacity = (size_t)(sector->pointscount - 2) * 3;

		sector->indices = MemCache_Alloc(indexcapacity * sizeof(*sector->indices));

		if (!sector->indices)
			goto error;

		if (!Geometry_TriangulatePolygon(
			sector->points,
			sector->pointscount,
			sector->indices,
			indexcapacity,
			&sector->trianglecount,
			sector->normal)
		)
		{
			Log_Writef(LOG_ERROR, "Failed to triangulate sector %u in chunk %u", i, chunk);
			goto error;
		}
	}

	if (data->header.entitycount)
	{
		if (data->header.entitycount > SIZE_MAX / sizeof(*data->entities))
			goto error;

		size_t entitybytes = sizeof(*data->entities) * data->header.entitycount;
		data->entities = MemCache_Alloc(entitybytes);

		if (!data->entities)
			goto error;

		if (!ReadChunkBytes(file, data->entities, entitybytes, &remaining))
			goto error;
	}

	areadata->loadedchunks[chunk] = data;

	return(data);

error:
	FreeChunk(data);
	return(NULL);
}

void World_UnloadChunk(world_t *world, unsigned int area, unsigned int chunk)
{
	if (!world || area >= world->header.areacount)
		return;

	areaheader_t *areadata = &world->areas[area];

	if (chunk >= areadata->chunkcount)
		return;

	worldchunk_t *data = areadata->loadedchunks[chunk];

	if (!data)
		return;

	FreeChunk(data);

	areadata->loadedchunks[chunk] = NULL;
}

void World_Update(world_t * world, const vec3_t *position, unsigned int renderdistance)
{
	if (!world || !position)
		return;

	int64_t xplayer = (int64_t)floorf(position->x / WLD_CHUNK_SIZE);
	int64_t yplayer = (int64_t)floorf(position->z / WLD_CHUNK_SIZE);

	for (unsigned int a=0; a<world->header.areacount; a++)
	{
		areaheader_t *area = &world->areas[a];

		for (unsigned int c=0; c<area->chunkcount; c++)
		{
			chunkref_t *ref = &area->chunks[c];

			int64_t dx = (int64_t)ref->xpos - xplayer;
			int64_t dy = (int64_t)ref->ypos - yplayer;

			if (dx < 0) dx = -dx;
			if (dy < 0) dy = -dy;

			bool inrange =
				dx <= renderdistance &&
				dy <= renderdistance;

			if (inrange)
			{
				if (!area->loadedchunks[c])
					World_LoadChunk(world, a, c);
			}

			else
			{
				if (area->loadedchunks[c])
					World_UnloadChunk(world, a, c);
			}
		}
	}
}
