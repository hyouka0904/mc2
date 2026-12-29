#ifndef _VECTOR_H_
#define _VECTOR_H_

// ATTENTION: Include this file AFTER STL headers if us use STL
//#pragma message("Include " __FILE__  " AFTER STL headers")


/** \file
Standard 3D math definitions and routines
*/

#include <math.h>
#ifndef PI
#define PI 3.1415926535f
#endif
#ifndef M_PI
#define M_PI PI
#endif


struct half {
	unsigned short sh;

	half(){};
    half(const float x);
	operator float () const;
};

/* --------------------------------------------------------------------------------- */


/** 2D single-precision floating-point vector */
struct vec2 {
	float x, y;

	vec2():x(0),y(0) {}
	explicit vec2(const float iv){
		x = y = iv;
	}
	vec2(const float ix, const float iy){
		x = ix;
		y = iy;
	}

	operator float *(){ return &x; }
	operator const float *() const { return &x; }

	void operator += (const vec2 &v);
	void operator -= (const vec2 &v);
	void operator *= (const float s);
	void operator *= (const vec2 &v);
	void operator /= (const float s);
	void operator /= (const vec2 &v);
};

vec2 operator + (const vec2 &u, const vec2 &v);
vec2 operator + (const vec2 &v, const float s);
vec2 operator - (const vec2 &u, const vec2 &v);
vec2 operator - (const vec2 &v, const float s);
vec2 operator - (const vec2 &v);
vec2 operator * (const vec2 &u, const vec2 &v);
vec2 operator * (const float s, const vec2 &v);
vec2 operator * (const vec2 &v, const float s);
vec2 operator / (const vec2 &u, const vec2 &v);
vec2 operator / (const vec2 &v, const float s);

bool operator == (const vec2 &u, const vec2 &v);
bool operator != (const vec2 &u, const vec2 &v);

/** 3D single-precision floating-point vector */
struct vec3 {
	float x, y, z;

	vec3():x(0),y(0), z(0) {}
	explicit vec3(const float iv){
		x = y = z = iv;
	}
	vec3(const vec2 &xy, const float iz){
		x = xy.x;
		y = xy.y;
		z = iz;
	}
	vec3(const float ix, const float iy, const float iz){
		x = ix;
		y = iy;
		z = iz;
	}

	operator float *(){ return &x; }
	operator const float *() const { return &x; }

	void operator += (const vec3 &v);
	void operator -= (const vec3 &v);
	void operator *= (const float s);
	void operator *= (const vec3 &v);
	void operator /= (const float s);
	void operator /= (const vec3 &v);

};

vec3 operator + (const vec3 &u, const vec3 &v);
vec3 operator + (const vec3 &v, const float s);
vec3 operator - (const vec3 &u, const vec3 &v);
vec3 operator - (const vec3 &v, const float s);
vec3 operator - (const vec3 &v);
vec3 operator * (const vec3 &u, const vec3 &v);
vec3 operator * (const float s, const vec3 &v);
vec3 operator * (const vec3 &v, const float s);
vec3 operator / (const vec3 &u, const vec3 &v);
vec3 operator / (const vec3 &v, const float s);

bool operator == (const vec3 &u, const vec3 &v);
bool operator != (const vec3 &u, const vec3 &v);

/** 4D single-precision floating-point vector */
struct vec4 {
	float x, y, z, w;

	vec4():x(0),y(0), z(0), w(0) {}
	explicit vec4(const float iv){
		x = y = z = w = iv;
	}
	vec4(const float ix, const float iy, const float iz, const float iw){
		x = ix;
		y = iy;
		z = iz;
		w = iw;
	}
	vec4(const vec2 &xy, const float iz, const float iw){
		x = xy.x;
		y = xy.y;
		z = iz;
		w = iw;
	}
	vec4(const vec2 &xy, const vec2 &zw){
		x = xy.x;
		y = xy.y;
		z = zw.x;
		w = zw.y;
	}
	vec4(const vec3 &xyz, const float iw){
		x = xyz.x;
		y = xyz.y;
		z = xyz.z;
		w = iw;
	}

	// ps3 interface support
	explicit vec4(const vec3& xyz) {
		x = xyz.x;
		y = xyz.y;
		z = xyz.z;
		w = 0.0f;
	}

	//

	operator float *(){ return &x; }
	operator const float *() const { return &x; }

	vec4 zyxw() const { return vec4(z, y, x, w); }

	void operator += (const vec4 &v);
	void operator -= (const vec4 &v);
	void operator *= (const float s);
	void operator *= (const vec4 &v);
	void operator /= (const float s);
	void operator /= (const vec4 &v);

};

vec4 operator + (const vec4 &u, const vec4 &v);
vec4 operator + (const vec4 &v, const float s);
vec4 operator - (const vec4 &u, const vec4 &v);
vec4 operator - (const vec4 &v, const float s);
vec4 operator - (const vec4 &v);
vec4 operator * (const vec4 &u, const vec4 &v);
vec4 operator * (const float s, const vec4 &v);
vec4 operator * (const vec4 &v, const float s);
vec4 operator / (const vec4 &u, const vec4 &v);
vec4 operator / (const vec4 &v, const float s);

bool operator == (const vec4 &u, const vec4 &v);
bool operator != (const vec4 &u, const vec4 &v);


/** 4D integer vector */
struct ivec4 {
	int x, y, z, w;

	ivec4():x(0),y(0), z(0), w(0){}
	ivec4(const int iv){
		x = y = z = w = iv;
	}
	ivec4(const int ix, const int iy, const int iz, const int iw){
		x = ix;
		y = iy;
		z = iz;
		w = iw;
	}
	operator const int *() const { return &x;	}
};


float dot(const vec2 &u, const vec2 &v);
float dot(const vec3 &u, const vec3 &v);
float dot(const vec4 &u, const vec4 &v);

/** Fit t to an S-Curve */


#ifdef min
#undef min
#endif


#ifdef max
#undef max
#endif

/** Returns the lesser of two vectors */
template <typename DATA_TYPE>
inline DATA_TYPE min(const DATA_TYPE x, const DATA_TYPE y){
	return (x < y)? x : y;
}

/** Returns the greater of two vectors */
template <typename DATA_TYPE>
inline DATA_TYPE max(const DATA_TYPE x, const DATA_TYPE y){
	return (x > y)? x : y;
}

vec2 min(const vec2 u, const vec2 v);
vec2 max(const vec2 u, const vec2 v);
vec3 min(const vec3 u, const vec3 v);
vec3 max(const vec3 u, const vec3 v);
vec4 min(const vec4 u, const vec4 v);
vec4 max(const vec4 u, const vec4 v);

/** Clamps x to [lower-upper] */
template <typename DATA_TYPE>
inline DATA_TYPE clamp(const DATA_TYPE x, const float lower, const float upper){
	return max(min(x, DATA_TYPE(upper)), DATA_TYPE(lower));
}

/** Clamps x to [0-1] */
#define saturate(x) clamp(x, 0, 1)

/** Compute the square of the input x */
template <typename DATA_TYPE>
inline DATA_TYPE sqr(const DATA_TYPE x){
	return x * x;
}

float length(const vec2 &v);
float length(const vec3 &v);
float length(const vec4 &v);

/** Compute the distance between two nD vectors, where n is [2-4] */
//#define distance(u, v) length((u) - (v))

/** Compute the cross product of two 3D vectors */

/** Convert RGBE format to RGB format */

/** Convert 4 floats into a single DWORD value. @{ */
//@}



/** 2x2 matrix */
struct mat2 {
	float elem[2][2];

	mat2(){}
	mat2(const float m00, const float m01,
		const float m10, const float m11){
			elem[0][0] = m00; elem[0][1] = m01;
			elem[1][0] = m10; elem[1][1] = m11;
	}
	mat2(const vec2 &v0, const vec2 &v1){
		elem[0][0] = v0.x; elem[0][1] = v0.y;
		elem[1][0] = v1.x; elem[1][1] = v1.y;
	}

	operator const float *() const { return (const float *) elem; }

};

mat2 operator + (const mat2 &m, const mat2 &n);
mat2 operator - (const mat2 &m, const mat2 &n);
mat2 operator - (const mat2 &m);
mat2 operator * (const mat2 &m, const mat2 &n);
vec2 operator * (const mat2 &m, const vec2 &v);
mat2 operator * (const mat2 &m, const float x);

/** 3x3 matrix */
struct mat3 {
	float elem[3][3];

	mat3(){}
	mat3(const float m00, const float m01, const float m02,
		const float m10, const float m11, const float m12,
		const float m20, const float m21, const float m22){
			elem[0][0] = m00; elem[0][1] = m01; elem[0][2] = m02;
			elem[1][0] = m10; elem[1][1] = m11; elem[1][2] = m12;
			elem[2][0] = m20; elem[2][1] = m21; elem[2][2] = m22;
	}
	mat3(const vec3 &v0, const vec3 &v1, const vec3 &v2){
		elem[0][0] = v0.x; elem[0][1] = v0.y; elem[0][2] = v0.z;
		elem[1][0] = v1.x; elem[1][1] = v1.y; elem[1][2] = v1.z;
		elem[2][0] = v2.x; elem[2][1] = v2.y; elem[2][2] = v2.z;
	}

	operator const float *() const { return (const float *) elem; }
};

mat3 operator + (const mat3 &m, const mat3 &n);
mat3 operator - (const mat3 &m, const mat3 &n);
mat3 operator - (const mat3 &m);
mat3 operator * (const mat3 &m, const mat3 &n);
vec3 operator * (const mat3 &m, const vec3 &v);
mat3 operator * (const mat3 &m, const float x);

mat3 operator ! (const mat3 &m);

/** 4x4 matrix */
struct mat4 {
	float elem[4][4];

	mat4(){}
	mat4(const float m00, const float m01, const float m02, const float m03,
		const float m10, const float m11, const float m12, const float m13,
		const float m20, const float m21, const float m22, const float m23,
		const float m30, const float m31, const float m32, const float m33){
			elem[0][0] = m00; elem[0][1] = m01; elem[0][2] = m02; elem[0][3] = m03;
			elem[1][0] = m10; elem[1][1] = m11; elem[1][2] = m12; elem[1][3] = m13;
			elem[2][0] = m20; elem[2][1] = m21; elem[2][2] = m22; elem[2][3] = m23;
			elem[3][0] = m30; elem[3][1] = m31; elem[3][2] = m32; elem[3][3] = m33;
	}
	mat4(const vec4 &v0, const vec4 &v1, const vec4 &v2, const vec4 &v3){
		elem[0][0] = v0.x; elem[0][1] = v0.y; elem[0][2] = v0.z; elem[0][3] = v0.w;
		elem[1][0] = v1.x; elem[1][1] = v1.y; elem[1][2] = v1.z; elem[1][3] = v1.w;
		elem[2][0] = v2.x; elem[2][1] = v2.y; elem[2][2] = v2.z; elem[2][3] = v2.w;
		elem[3][0] = v3.x; elem[3][1] = v3.y; elem[3][2] = v3.z; elem[3][3] = v3.w;
	}

	vec3 getRightVec()   const { return vec3(elem[0][0], elem[0][1], elem[0][2]); }
	vec3 getUpVec()      const { return vec3(elem[1][0], elem[1][1], elem[1][2]); }
	vec3 getForwardVec() const { return vec3(elem[2][0], elem[2][1], elem[2][2]); }

	operator const float *() const { return (const float *) elem; }

	void setRow(int idx, const vec4& row) {
		elem[idx][0] = row.x; elem[idx][1] = row.y; elem[idx][2] = row.z; elem[idx][3] = row.w;
	}

	static mat4 identity();
};

mat4 operator + (const mat4 &m, const mat4 &n);
mat4 operator - (const mat4 &m, const mat4 &n);
mat4 operator - (const mat4 &m);
mat4 operator * (const mat4 &m, const mat4 &n);
vec4 operator * (const mat4 &m, const vec4 &v);
mat4 operator * (const mat4 &m, const float x);

mat4 operator ! (const mat4 &m);

/** Computes a 2x2 rotation matrix about a given angle */

/** Computes an NxN rotation matrix about a (set of) given angle(s). @{ */

mat4 rotateX4(const float angle);
mat4 rotateY4(const float angle);
//@}

/** Creates a 4x4 translation matrix by the input vector */

/** Creates an orthographic projection matrix */

/** Creates a perspective-correct projection matrix */

/** Creates a perspective-correct projection matrix */

/** Creates a shadow projection matrix */

/** Creates a mirror matrix for a given plane */

/** Creates a modelview matrix for rendering to a given cubemap face */

/** Creates a projection matrix for rendering to a cubemap */

/** Creates a standard view matrix */

/** Converts a column-major 4x4 matrix to a row-major 4x4 matrix */

/** Pegs the geometry to the far clipping plane. Useful for instance for skyboxes. */

/** Returns an NxN identity matrix. @{ */
mat4 identity4();
//@}

/** Returns an NxN scaling matrix. @{ */
//@}

/** HLSL (High-Level Shading Language) notation of basic types. @{ */
// needed to cemment this because of conflicts with mayas float2,3,4

typedef ivec4 int4;

typedef mat2 float2x2;
typedef mat3 float3x3;
typedef mat4 float4x4;
//@}




#endif // _VECTOR_H_
