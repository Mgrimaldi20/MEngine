#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "renderer/world.h"

bool Geometry_TriangulatePolygon(
	const worldpoint_t *input,
	size_t pointcount,
	uint32_t *indices,
	size_t indexcapacity,
	size_t *trianglecount,
	float normal[3]
);
