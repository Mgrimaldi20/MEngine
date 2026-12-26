#include <math.h>
#include "emgl.h"
#include "camera.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void Camera_Init(camera_t *camera)
{
	camera->pos = (vec3_t){ 0.0f, 0.0f, 0.0f };

	camera->pitch = 0.0f;
	camera->yaw = 0.0f;

	camera->fov = 60.0f;
	camera->nearplane = 0.1f;
	camera->farplane = 1000.0f;
}

void Camera_Apply(const camera_t * camera)
{
	float pitch = camera->pitch * (float)(M_PI / 180.0);
	float yaw = camera->yaw * (float)(M_PI / 180.0);

	float forward_x = sinf(yaw) * cosf(pitch);
	float forward_y = sinf(pitch);
	float forward_z = cosf(yaw) * cosf(pitch);

	gluLookAt(
		camera->pos.x,
		camera->pos.y,
		camera->pos.z,

		camera->pos.x + forward_x,
		camera->pos.y + forward_y,
		camera->pos.z + forward_z,

		0.0f, 1.0f, 0.0f
	);
}
