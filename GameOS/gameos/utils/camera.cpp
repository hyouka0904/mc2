#include <assert.h>

#include "utils/vec.h"
#include "utils/camera.h"

//#include <GL/glew.h>
//#include <graphics/gl_utils.h>
#include "utils/matrix.h"

camera::camera():rot_x(0), rot_y(0), dist(0)
{
	memset(pos, 0, sizeof(pos));
	pos[2] = -5;

	memset(lookat, 0, sizeof(lookat));
	memset(right, 0, sizeof(right));
	memset(up, 0, sizeof(up));
	lookat[2] = right[0] = up[1] = 1.0f;
	dx = dy = dz = 0;
	move_scale = .1f;

	proj_ = mat4::identity();
	inv_proj_ = mat4::identity();
	view_ = mat4::identity();
	inv_view_ = mat4::identity();
	world_ = mat4::identity();
	view_proj_inv_ = mat4::identity();
}

void camera::update(float dt)
{
	mat4 rotX = rotateY4(rot_x);
	mat4 rotY = rotateX4(rot_y);

	mat4 matrot = rotY*rotX;

	//vec4 dpos = matrot*vec4(dx, 0, dz, 1);

	vec3 p(pos[0], pos[1], pos[2]);

	
	p += dx*matrot.getRightVec();
	p += dy*matrot.getUpVec();
	p += dz*matrot.getForwardVec();

	pos[0] = p.x;
	pos[1] = p.y;
	pos[2] = p.z;
	pos[3] = 0;

	// build view matrix
	view_ = mat4::identity();
	view_.setRow(0, vec4(matrot.getRightVec(), dot(-p, matrot.getRightVec() )));
	view_.setRow(1, vec4(matrot.getUpVec(), dot(-p, matrot.getUpVec() )));
	view_.setRow(2, vec4(matrot.getForwardVec(), dot(-p,matrot.getForwardVec() )));


	// build inverted view matrix
	float inv[16];
	glu_InvertMatrixf((const float*)view_, inv);
	mat4 invView( 
		inv[0], inv[1], inv[2], inv[3],
		inv[4], inv[5], inv[6], inv[7],	
		inv[8], inv[9], inv[10], inv[11],	
		inv[12], inv[13], inv[14], inv[15]
	);
	inv_view_ = invView;

	view_proj_inv_ = inv_view_*inv_proj_;

	// test sample point: should be the same as in kernel
	
	vec3 v = invView.getForwardVec();
	lookat[0] = v.x; lookat[1] = v.y; lookat[2] = v.z; lookat[3] = 0.0f;
	v = invView.getRightVec();
	right[0] = v.x; right[1] = v.y; right[2] = v.z; right[3] = 0.0f;
	v = invView.getUpVec();
	up[0] = v.x; up[1] = v.y; up[2] = v.z; up[3] = 0.0f;
	
	dx = dy = dz = 0;

	
}

