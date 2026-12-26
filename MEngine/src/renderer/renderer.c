#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include "common/common.h"
#include "emgl.h"
#include "renderer.h"

static world_t *world;
static camera_t *camera;

static void RenderWorld(void)
{
	if (!world)
		return;

	for (unsigned int a = 0;
		a < world->header.areacount; a++)
	{
		areaheader_t *area = &world->areas[a];

		for (unsigned int c = 0;
			c < area->chunkcount; c++)
		{
			worldchunk_t *chunk = area->loadedchunks[c];

			if (!chunk)
				continue;

			for (unsigned int s = 0;
				s < chunk->header.sectorcount; s++)
			{
				worldsector_t *sector = &chunk->sectors[s];

				glNormal3fv(sector->normal);

				glBegin(GL_TRIANGLES);

				for (size_t i=0; i<sector->trianglecount*3; i++)
				{
					uint32_t index = sector->indices[i];
					worldpoint_t *point = &sector->points[index];

					glVertex3f((GLfloat)point->x, (GLfloat)point->y, (GLfloat)point->z);
				}

				glEnd();
			}
		}
	}
}

void Renderer_SetWorld(const world_t *wld)
{
	world = wld;
}

void Renderer_SetCamera(const camera_t *cam)
{
	camera = cam;
}

/*
* Function: Render_StartFrame
* Clears the screen and depth buffer, ready for rendering
*/
void Render_StartFrame(void)
{
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // clear the screen and depth buffer
}

/*
* Function: Render_Frame
* Renders the scene and all components both 2D and 3D
*/
void Render_Frame(void)
{
	if (world)
		World_Update(world, &camera->pos, glstate.rdist);

	// set up for 3D rendering
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	gluPerspective(
		camera->fov,
		(GLdouble)glstate.width / (GLdouble)glstate.height,
		camera->nearplane,
		camera->farplane
	);
	
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	Camera_Apply(camera);
	RenderWorld();

	glPopMatrix();

	// switch to 2D orthographic projection
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();	// reset the current modelview matrix
	gluOrtho2D(0.0, 1.0, 0.0, 1.0);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// TODO: add 2D rendering code here

	glPopMatrix();
}

/*
* Function: Render_EndFrame
* Swaps the buffers to display the rendered frame
*/
void Render_EndFrame(void)
{
	GLWnd_SwapBuffers();
}
