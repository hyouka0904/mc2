#ifndef __CAMERA_H__
#define __CAMERA_H__

#include <memory.h>
#include "utils/vec.h"

struct camera
{
    camera();

	void update(float dt);
	

//private:

    float rot_x;
    float rot_y;
    float dist;
	float dx;
	float dy;
	float dz;
	float move_scale;

	float pos[4];
	float lookat[4];
	float right[4];
	float up[4];

	mat4 proj_;
	mat4 inv_proj_;
	mat4 view_;
	mat4 inv_view_;
	mat4 world_;
	mat4 view_proj_inv_;

	
	
};


#endif // __CAMERA_H__
