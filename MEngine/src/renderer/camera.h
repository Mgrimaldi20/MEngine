#pragma once

typedef struct
{
	float x;
	float y;
	float z;
} vec3_t;

typedef struct
{
	vec3_t pos;
	float pitch;
	float yaw;
	float fov;
	float nearplane;
	float farplane;
} camera_t;

void Camera_Init(camera_t *camera);
void Camera_Apply(const camera_t *camera);
