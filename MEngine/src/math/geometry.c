#include <math.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include "common/common.h"
#include "geometry.h"

typedef struct
{
	long double x;
	long double y;
} point2d_t;

static long double Cross2D(const point2d_t *a, const point2d_t *b, const point2d_t *c)
{
	return((b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x));
}

static bool PointInTriangle(
	const point2d_t *p,
	const point2d_t *a,
	const point2d_t *b,
	const point2d_t *c,
	long double orientation,
	long double epsilon
)
{
	long double ab = Cross2D(a, b, p) * orientation;
	long double bc = Cross2D(b, c, p) * orientation;
	long double ca = Cross2D(c, a, p) * orientation;

	return(ab >= -epsilon && bc >= -epsilon && ca >= -epsilon);
}

static long double CalculateArea(const point2d_t *points, const uint32_t *vertices, size_t count)
{
	long double area = 0.0L;

	for (size_t i=0; i<count; i++)
	{
		const point2d_t *a = &points[vertices[i]];
		const point2d_t *b = &points[vertices[(i + 1) % count]];

		area += a->x * b->y - b->x * a->y;
	}

	return(area * 0.5L);
}

static size_t RemoveRedundantVertices(const point2d_t *points, uint32_t *vertices, size_t count, long double epsilon)
{
	bool changed = true;

	while (changed && count > 3)
	{
		changed = false;

		for (size_t i=0; i<count; i++)
		{
			size_t prev = (i + count - 1) % count;
			size_t next = (i + 1) % count;

			const point2d_t *a = &points[vertices[prev]];
			const point2d_t *b = &points[vertices[i]];
			const point2d_t *c = &points[vertices[next]];

			long double cross = Cross2D(a, b, c);

			long double abx = b->x - a->x;
			long double aby = b->y - a->y;
			long double bcx = b->x - c->x;
			long double bcy = b->y - c->y;

			long double dot = abx * bcx + aby * bcy;

			bool duplicate = fabsl(b->x - a->x) <= epsilon && fabsl(b->y - a->y) <= epsilon;
			bool collinear = fabsl(cross) <= epsilon && dot <= epsilon;

			if (duplicate || collinear)
			{
				memmove(&vertices[i], &vertices[i + 1], (count - i - 1) * sizeof(*vertices));
				count--;
				changed = true;
				break;
			}
		}
	}

	return count;
}

bool Geometry_TriangulatePolygon(
	const worldpoint_t *input,
	size_t pointcount,
	uint32_t *indices,
	size_t indexcapacity,
	size_t *trianglecount,
	float normal[3]
)
{
	if (trianglecount)
		*trianglecount = 0;

	if (!input || !indices || !trianglecount || pointcount < 3 || pointcount > UINT32_MAX)
		return false;

	if (pointcount - 2 > SIZE_MAX / 3 || indexcapacity < (pointcount - 2) * 3)
		return false;

	point2d_t *projected = MemCache_Alloc(sizeof(*projected) * pointcount);
	uint32_t *vertices = MemCache_Alloc(sizeof(*vertices) * pointcount);

	if (!projected || !vertices)
		goto error;

	long double nx = 0.0L;
	long double ny = 0.0L;
	long double nz = 0.0L;

	for (size_t i=0; i<pointcount; i++)
	{
		const worldpoint_t *a = &input[i];
		const worldpoint_t *b = &input[(i + 1) % pointcount];

		nx += ((long double)a->y - b->y) * ((long double)a->z + b->z);
		ny += ((long double)a->z - b->z) * ((long double)a->x + b->x);
		nz += ((long double)a->x - b->x) * ((long double)a->y + b->y);
	}

	long double normallen = sqrtl(nx * nx + ny * ny + nz * nz);

	if (normallen <= 1e-12L)
		goto error;

	if (normal)
	{
		normal[0] = (float)(nx / normallen);
		normal[1] = (float)(ny / normallen);
		normal[2] = (float)(nz / normallen);
	}

	long double ax = fabsl(nx);
	long double ay = fabsl(ny);
	long double az = fabsl(nz);

	unsigned int dominantaxis;

	if (ax >= ay && ax >= az)
		dominantaxis = 0;

	else if (ay >= ax && ay >= az)
		dominantaxis = 1;

	else
		dominantaxis = 2;

	for (size_t i=0; i<pointcount; i++)
	{
		switch (dominantaxis)
		{
			case 0:
				projected[i].x = input[i].y;
				projected[i].y = input[i].z;
				break;

			case 1:
				projected[i].x = input[i].x;
				projected[i].y = input[i].z;
				break;

			default:
				projected[i].x = input[i].x;
				projected[i].y = input[i].y;
				break;
		}

		vertices[i] = (uint32_t)i;
	}

	const long double epsilon = 1e-12L;

	size_t vertexcnt = RemoveRedundantVertices(projected, vertices, pointcount, epsilon);

	if (vertexcnt < 3)
		goto error;

	long double area = CalculateArea(projected, vertices, vertexcnt);

	if (fabsl(area) <= epsilon)
		goto error;

	long double orientation = area > 0.0L ? 1.0L : -1.0L;

	size_t trianglecnt = 0;

	while (vertexcnt > 3)
	{
		bool earfound = false;

		for (size_t i=0; i<vertexcnt; i++)
		{
			size_t prev = (i + vertexcnt - 1) % vertexcnt;
			size_t next = (i + 1) % vertexcnt;

			uint32_t ia = vertices[prev];
			uint32_t ib = vertices[i];
			uint32_t ic = vertices[next];

			const point2d_t *a = &projected[ia];
			const point2d_t *b = &projected[ib];
			const point2d_t *c = &projected[ic];

			if (Cross2D(a, b, c) * orientation <= epsilon)
				continue;

			bool containsvertex = false;

			for (size_t j=0; j<vertexcnt; j++)
			{
				if (j == prev || j == i || j == next)
					continue;

				const point2d_t *p = &projected[vertices[j]];

				if (PointInTriangle(p, a, b, c, orientation, epsilon))
				{
					containsvertex = true;
					break;
				}
			}

			if (containsvertex)
				continue;

			indices[trianglecnt * 3 + 0] = ia;
			indices[trianglecnt * 3 + 1] = ib;
			indices[trianglecnt * 3 + 2] = ic;

			trianglecnt++;

			memmove(
				&vertices[i],
				&vertices[i + 1],
				(vertexcnt - i - 1) * sizeof(*vertices));

			vertexcnt--;
			earfound = true;
			break;
		}

		if (!earfound)
			goto error;
	}

	uint32_t ia = vertices[0];
	uint32_t ib = vertices[1];
	uint32_t ic = vertices[2];

	if (Cross2D(
		&projected[ia],
		&projected[ib],
		&projected[ic]) * orientation <= epsilon)
		goto error;

	indices[trianglecnt * 3 + 0] = ia;
	indices[trianglecnt * 3 + 1] = ib;
	indices[trianglecnt * 3 + 2] = ic;

	trianglecnt++;

	*trianglecount = trianglecnt;

	MemCache_Free(projected);
	MemCache_Free(vertices);

	return true;

error:
	if (projected)
		MemCache_Free(projected);

	if (vertices)
		MemCache_Free(vertices);

	return false;
}
