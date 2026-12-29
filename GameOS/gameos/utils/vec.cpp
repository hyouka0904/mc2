#include "vec.h"
#include <memory.h>

half::half(const float x){
	union {
		float floatI;
		unsigned int i;
	};
	floatI = x;

	int e = ((i >> 23) & 0xFF) - 112;
	int m =  i & 0x007FFFFF;

	sh = (i >> 16) & 0x8000;
	if (e <= 0){
		// Denorm
		m = ((m | 0x00800000) >> (1 - e)) + 0x1000;
		sh |= (m >> 13);
	} else if (e == 143){
		sh |= 0x7C00;
		if (m != 0){
			// NAN
			m >>= 13;
			sh |= m | (m == 0);
		}
	} else {
		m += 0x1000;
		if (m & 0x00800000){
			// Mantissa overflow
			m = 0;
			e++;
		}
		if (e >= 31){
			// Exponent overflow
			sh |= 0x7C00;
		} else {
			sh |= (e << 10) | (m >> 13);
		}
	}
}

half::operator float () const {
	union {
		unsigned int s;
		float result;
	};

	s = (sh & 0x8000) << 16;
	unsigned int e = (sh >> 10) & 0x1F;
	unsigned int m = sh & 0x03FF;

	if (e == 0){
		// +/- 0
		if (m == 0) return result;

		// Denorm
		while ((m & 0x0400) == 0){
			m += m;
			e--;
		}
		e++;
		m &= ~0x0400;
	} else if (e == 31){
		// INF / NAN
		s |= 0x7F800000 | (m << 13);
		return result;
	}

	s |= ((e + 112) << 23) | (m << 13);

	return result;
}
/* --------------------------------------------------------------------------------- */

void vec2::operator += (const vec2 &v){
	x += v.x;
	y += v.y;
}

void vec2::operator -= (const vec2 &v){
	x -= v.x;
	y -= v.y;
}

void vec2::operator *= (const float s){
	x *= s;
	y *= s;
}

void vec2::operator *= (const vec2 &v){
	x *= v.x;
	y *= v.y;
}

void vec2::operator /= (const float s){
	x /= s;
	y /= s;
}

void vec2::operator /= (const vec2 &v){
	x /= v.x;
	y /= v.y;
}

vec2 operator + (const vec2 &u, const vec2 &v){
	return vec2(u.x + v.x, u.y + v.y);
}

vec2 operator + (const vec2 &v, const float s){
	return vec2(v.x + s, v.y + s);
}

vec2 operator - (const vec2 &u, const vec2 &v){
	return vec2(u.x - v.x, u.y - v.y);
}

vec2 operator - (const vec2 &v, const float s){
	return vec2(v.x - s, v.y - s);
}

vec2 operator - (const vec2 &v){
	return vec2(-v.x, -v.y);
}

vec2 operator * (const vec2 &u, const vec2 &v){
	return vec2(u.x * v.x, u.y * v.y);
}

vec2 operator * (const float s, const vec2 &v){
	return vec2(v.x * s, v.y * s);
}

vec2 operator * (const vec2 &v, const float s){
	return vec2(v.x * s, v.y * s);
}

vec2 operator / (const vec2 &u, const vec2 &v){
	return vec2(u.x / v.x, u.y / v.y);
}

vec2 operator / (const vec2 &v, const float s){
	return vec2(v.x / s, v.y / s);
}

bool operator == (const vec2 &u, const vec2 &v){
	return (u.x == v.x && u.y == v.y);
}

bool operator != (const vec2 &u, const vec2 &v){
	return (u.x != v.x || u.y != v.y);
}


void vec3::operator += (const vec3 &v){
	x += v.x;
	y += v.y;
	z += v.z;
}

void vec3::operator -= (const vec3 &v){
	x -= v.x;
	y -= v.y;
	z -= v.z;
}

void vec3::operator *= (const float s){
	x *= s;
	y *= s;
	z *= s;
}

void vec3::operator *= (const vec3 &v){
	x *= v.x;
	y *= v.y;
	z *= v.z;
}

void vec3::operator /= (const float s){
	x /= s;
	y /= s;
	z /= s;
}

void vec3::operator /= (const vec3 &v){
	x /= v.x;
	y /= v.y;
	z /= v.z;
}

vec3 operator + (const vec3 &u, const vec3 &v){
	return vec3(u.x + v.x, u.y + v.y, u.z + v.z);
}

vec3 operator + (const vec3 &v, const float s){
	return vec3(v.x + s, v.y + s, v.z + s);
}

vec3 operator - (const vec3 &u, const vec3 &v){
	return vec3(u.x - v.x, u.y - v.y, u.z - v.z);
}

vec3 operator - (const vec3 &v, const float s){
	return vec3(v.x - s, v.y - s, v.z - s);
}

vec3 operator - (const vec3 &v){
	return vec3(-v.x, -v.y, -v.z);
}

vec3 operator * (const vec3 &u, const vec3 &v){
	return vec3(u.x * v.x, u.y * v.y, u.z * v.z);
}

vec3 operator * (const float s, const vec3 &v){
	return vec3(v.x * s, v.y * s, v.z * s);
}

vec3 operator * (const vec3 &v, const float s){
	return vec3(v.x * s, v.y * s, v.z * s);
}

vec3 operator / (const vec3 &u, const vec3 &v){
	return vec3(u.x / v.x, u.y / v.y, u.z / v.z);
}

vec3 operator / (const vec3 &v, const float s){
	return vec3(v.x / s, v.y / s, v.z / s);
}

bool operator == (const vec3 &u, const vec3 &v){
	return (u.x == v.x && u.y == v.y && u.z == v.z);
}

bool operator != (const vec3 &u, const vec3 &v){
	return (u.x != v.x || u.y != v.y || u.z != v.z);
}


void vec4::operator += (const vec4 &v){
	x += v.x;
	y += v.y;
	z += v.z;
	w += v.w;
}

void vec4::operator -= (const vec4 &v){
	x -= v.x;
	y -= v.y;
	z -= v.z;
	w -= v.w;
}

void vec4::operator *= (const float s){
	x *= s;
	y *= s;
	z *= s;
	w *= s;
}

void vec4::operator *= (const vec4 &v){
	x *= v.x;
	y *= v.y;
	z *= v.z;
	w *= v.w;
}

void vec4::operator /= (const float s){
	x /= s;
	y /= s;
	z /= s;
	w /= s;
}

void vec4::operator /= (const vec4 &v){
	x /= v.x;
	y /= v.y;
	z /= v.z;
	w /= v.w;
}

vec4 operator + (const vec4 &u, const vec4 &v){
	return vec4(u.x + v.x, u.y + v.y, u.z + v.z, u.w + v.w);
}

vec4 operator + (const vec4 &v, const float s){
	return vec4(v.x + s, v.y + s, v.z + s, v.w + s);
}

vec4 operator - (const vec4 &u, const vec4 &v){
	return vec4(u.x - v.x, u.y - v.y, u.z - v.z, u.w - v.w);
}

vec4 operator - (const vec4 &v, const float s){
	return vec4(v.x - s, v.y - s, v.z - s, v.w - s);
}

vec4 operator - (const vec4 &v){
	return vec4(-v.x, -v.y, -v.z, -v.w);
}

vec4 operator * (const vec4 &u, const vec4 &v){
	return vec4(u.x * v.x, u.y * v.y, u.z * v.z, u.w * v.w);
}

vec4 operator * (const float s, const vec4 &v){
	return vec4(v.x * s, v.y * s, v.z * s, v.w * s);
}

vec4 operator * (const vec4 &v, const float s){
	return vec4(v.x * s, v.y * s, v.z * s, v.w * s);
}

vec4 operator / (const vec4 &u, const vec4 &v){
	return vec4(u.x / v.x, u.y / v.y, u.z / v.z, u.w / v.w);
}

vec4 operator / (const vec4 &v, const float s){
	return vec4(v.x / s, v.y / s, v.z / s, v.w / s);
}

bool operator == (const vec4 &u, const vec4 &v){
	return (u.x == v.x && u.y == v.y && u.z == v.z && u.w == v.w);
}

bool operator != (const vec4 &u, const vec4 &v){
	return (u.x != v.x || u.y != v.y || u.z != v.z || u.w != v.w);
}

float dot(const vec2 &u, const vec2 &v){
	return u.x * v.x + u.y * v.y;
}

float dot(const vec3 &u, const vec3 &v){
	return u.x * v.x + u.y * v.y + u.z * v.z;
}

float dot(const vec4 &u, const vec4 &v){
	return u.x * v.x + u.y * v.y + u.z * v.z + u.w * v.w;
}

vec2 min(const vec2 u, const vec2 v){
	return vec2((u.x < v.x)? u.x : v.x, (u.y < v.y)? u.y : v.y);
}

vec2 max(const vec2 u, const vec2 v){
	return vec2((u.x > v.x)? u.x : v.x, (u.y > v.y)? u.y : v.y);
}

vec3 min(const vec3 u, const vec3 v){
	return vec3((u.x < v.x)? u.x : v.x, (u.y < v.y)? u.y : v.y, (u.z < v.z)? u.z : v.z);
}

vec3 max(const vec3 u, const vec3 v){
	return vec3((u.x > v.x)? u.x : v.x, (u.y > v.y)? u.y : v.y, (u.z > v.z)? u.z : v.z);
}

vec4 min(const vec4 u, const vec4 v){
	return vec4((u.x < v.x)? u.x : v.x, (u.y < v.y)? u.y : v.y, (u.z < v.z)? u.z : v.z, (u.w < v.w)? u.w : v.w);
}

vec4 max(const vec4 u, const vec4 v){
	return vec4((u.x > v.x)? u.x : v.x, (u.y > v.y)? u.y : v.y, (u.z > v.z)? u.z : v.z, (u.w > v.w)? u.w : v.w);
}

float length(const vec2 &v){
	return sqrtf(v.x * v.x + v.y * v.y);
}

float length(const vec3 &v){
	return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

float length(const vec4 &v){
	return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z + v.w * v.w);
}

mat2 operator + (const mat2 &m, const mat2 &n){
	return mat2(
		m.elem[0][0] + n.elem[0][0], m.elem[0][1] + n.elem[0][1],
		m.elem[1][0] + n.elem[1][0], m.elem[1][1] + n.elem[1][1]);
}

mat2 operator - (const mat2 &m, const mat2 &n){
	return mat2(
		m.elem[0][0] - n.elem[0][0], m.elem[0][1] - n.elem[0][1],
		m.elem[1][0] - n.elem[1][0], m.elem[1][1] - n.elem[1][1]);
}

mat2 operator - (const mat2 &m){
	return mat2(-m.elem[0][0], -m.elem[0][1], -m.elem[1][0], -m.elem[1][1]);
}

mat2 operator * (const mat2 &m, const mat2 &n){
	return mat2(
		m.elem[0][0] * n.elem[0][0] + m.elem[0][1] * n.elem[1][0],   m.elem[0][0] * n.elem[0][1] + m.elem[0][1] * n.elem[1][1],
		m.elem[1][0] * n.elem[0][0] + m.elem[1][1] * n.elem[1][0],   m.elem[1][0] * n.elem[0][1] + m.elem[1][1] * n.elem[1][1]);
}

vec2 operator * (const mat2 &m, const vec2 &v){
	return vec2(m.elem[0][0] * v.x + m.elem[0][1] * v.y, m.elem[1][0] * v.x + m.elem[1][1] * v.y);
}

mat2 operator * (const mat2 &m, const float x){
	mat2 mat;
	mat.elem[0][0] = m.elem[0][0] * x;
	mat.elem[0][1] = m.elem[0][1] * x;
	mat.elem[1][0] = m.elem[1][0] * x;
	mat.elem[1][1] = m.elem[1][1] * x;
	return mat;
}

mat3 operator + (const mat3 &m, const mat3 &n){
	return mat3(
		m.elem[0][0] + n.elem[0][0], m.elem[0][1] + n.elem[0][1], m.elem[0][2] + n.elem[0][2],
		m.elem[1][0] + n.elem[1][0], m.elem[1][1] + n.elem[1][1], m.elem[1][2] + n.elem[1][2],
		m.elem[2][0] + n.elem[2][0], m.elem[2][1] + n.elem[2][1], m.elem[2][2] + n.elem[2][2]);
}

mat3 operator - (const mat3 &m, const mat3 &n){
	return mat3(
		m.elem[0][0] - n.elem[0][0], m.elem[0][1] - n.elem[0][1], m.elem[0][2] - n.elem[0][2],
		m.elem[1][0] - n.elem[1][0], m.elem[1][1] - n.elem[1][1], m.elem[1][2] - n.elem[1][2],
		m.elem[2][0] - n.elem[2][0], m.elem[2][1] - n.elem[2][1], m.elem[2][2] - n.elem[2][2]);
}

mat3 operator - (const mat3 &m){
	return mat3(
		-m.elem[0][0], -m.elem[0][1], -m.elem[0][2],
		-m.elem[1][0], -m.elem[1][1], -m.elem[1][2],
		-m.elem[2][0], -m.elem[2][1], -m.elem[2][2]);
}

mat3 operator * (const mat3 &m, const mat3 &n){
	mat3 mat;

	for (unsigned int k = 0; k < 3; k++){
		for (unsigned int j = 0; j < 3; j++){
			mat.elem[k][j] = 0;
			for (unsigned int i = 0; i < 3; i++){
				mat.elem[k][j] += m.elem[k][i] * n.elem[i][j];
			}
		}
	}
	return mat;
}

vec3 operator * (const mat3 &m, const vec3 &v){
	return vec3(
		m.elem[0][0] * v.x + m.elem[0][1] * v.y + m.elem[0][2] * v.z,
		m.elem[1][0] * v.x + m.elem[1][1] * v.y + m.elem[1][2] * v.z,
		m.elem[2][0] * v.x + m.elem[2][1] * v.y + m.elem[2][2] * v.z);
}

mat3 operator * (const mat3 &m, const float x){
	mat3 mat;
	for (unsigned int j = 0; j < 3; j++){
		for (unsigned int i = 0; i < 3; i++){
			mat.elem[j][i] = m.elem[j][i] * x;
		}
	}
	return mat;
}

mat3 operator ! (const mat3 &m){
	float p0 = m.elem[1][1] * m.elem[2][2] - m.elem[2][1] * m.elem[1][2];
	float p1 = m.elem[1][2] * m.elem[2][0] - m.elem[1][0] * m.elem[2][2];
	float p2 = m.elem[1][0] * m.elem[2][1] - m.elem[1][1] * m.elem[2][0];

	float invDet = 1.0f / (m.elem[0][0] * p0 + m.elem[0][1] * p1 + m.elem[0][2] * p2);

	return mat3(
		p0, m.elem[2][1] * m.elem[0][2] - m.elem[0][1] * m.elem[2][2], m.elem[0][1] * m.elem[1][2] - m.elem[1][1] * m.elem[0][2],
		p1, m.elem[0][0] * m.elem[2][2] - m.elem[2][0] * m.elem[0][2], m.elem[1][0] * m.elem[0][2] - m.elem[0][0] * m.elem[1][2],
		p2, m.elem[2][0] * m.elem[0][1] - m.elem[0][0] * m.elem[2][1], m.elem[0][0] * m.elem[1][1] - m.elem[0][1] * m.elem[1][0]) * invDet;
}


mat4 operator + (const mat4 &m, const mat4 &n){
	mat4 mat;
	for (unsigned int i = 0; i < 16; i++){
		((float *) &mat)[i] = ((float *) &m)[i] + ((float *) &n)[i];
	}
	return mat;
}

mat4 operator - (const mat4 &m, const mat4 &n){
	mat4 mat;
	for (unsigned int i = 0; i < 16; i++){
		((float *) &mat)[i] = ((float *) &m)[i] - ((float *) &n)[i];
	}
	return mat;
}

mat4 operator - (const mat4 &m){
	mat4 mat;
	for (unsigned int i = 0; i < 16; i++){
		((float *) &mat)[i] = -((float *) &m)[i];
	}
	return mat;
}

mat4 operator * (const mat4 &m, const mat4 &n){
	mat4 mat;
	for (unsigned int k = 0; k < 4; k++){
		for (unsigned int j = 0; j < 4; j++){
			mat.elem[k][j] = 0;
			for (unsigned int i = 0; i < 4; i++){
				mat.elem[k][j] += m.elem[k][i] * n.elem[i][j];
			}
		}
	}
	return mat;
}

vec4 operator * (const mat4 &m, const vec4 &v){
	return vec4(
		m.elem[0][0] * v.x + m.elem[0][1] * v.y + m.elem[0][2] * v.z + m.elem[0][3] * v.w,
		m.elem[1][0] * v.x + m.elem[1][1] * v.y + m.elem[1][2] * v.z + m.elem[1][3] * v.w,
		m.elem[2][0] * v.x + m.elem[2][1] * v.y + m.elem[2][2] * v.z + m.elem[2][3] * v.w,
		m.elem[3][0] * v.x + m.elem[3][1] * v.y + m.elem[3][2] * v.z + m.elem[3][3] * v.w);
}

mat4 operator * (const mat4 &m, const float x){
	mat4 mat;
	for (unsigned int j = 0; j < 4; j++){
		for (unsigned int i = 0; i < 4; i++){
			mat.elem[j][i] = m.elem[j][i] * x;
		}
	}
	return mat;
}

mat4 operator ! (const mat4 &m){
	mat4 mat;

	float p00 = m.elem[2][2] * m.elem[3][3];
	float p01 = m.elem[3][2] * m.elem[2][3];
	float p02 = m.elem[1][2] * m.elem[3][3];
	float p03 = m.elem[3][2] * m.elem[1][3];
	float p04 = m.elem[1][2] * m.elem[2][3];
	float p05 = m.elem[2][2] * m.elem[1][3];
	float p06 = m.elem[0][2] * m.elem[3][3];
	float p07 = m.elem[3][2] * m.elem[0][3];
	float p08 = m.elem[0][2] * m.elem[2][3];
	float p09 = m.elem[2][2] * m.elem[0][3];
	float p10 = m.elem[0][2] * m.elem[1][3];
	float p11 = m.elem[1][2] * m.elem[0][3];

	mat.elem[0][0] = (p00 * m.elem[1][1] + p03 * m.elem[2][1] + p04 * m.elem[3][1]) - (p01 * m.elem[1][1] + p02 * m.elem[2][1] + p05 * m.elem[3][1]);
	mat.elem[0][1] = (p01 * m.elem[0][1] + p06 * m.elem[2][1] + p09 * m.elem[3][1]) - (p00 * m.elem[0][1] + p07 * m.elem[2][1] + p08 * m.elem[3][1]);
	mat.elem[0][2] = (p02 * m.elem[0][1] + p07 * m.elem[1][1] + p10 * m.elem[3][1]) - (p03 * m.elem[0][1] + p06 * m.elem[1][1] + p11 * m.elem[3][1]);
	mat.elem[0][3] = (p05 * m.elem[0][1] + p08 * m.elem[1][1] + p11 * m.elem[2][1]) - (p04 * m.elem[0][1] + p09 * m.elem[1][1] + p10 * m.elem[2][1]);
	mat.elem[1][0] = (p01 * m.elem[1][0] + p02 * m.elem[2][0] + p05 * m.elem[3][0]) - (p00 * m.elem[1][0] + p03 * m.elem[2][0] + p04 * m.elem[3][0]);
	mat.elem[1][1] = (p00 * m.elem[0][0] + p07 * m.elem[2][0] + p08 * m.elem[3][0]) - (p01 * m.elem[0][0] + p06 * m.elem[2][0] + p09 * m.elem[3][0]);
	mat.elem[1][2] = (p03 * m.elem[0][0] + p06 * m.elem[1][0] + p11 * m.elem[3][0]) - (p02 * m.elem[0][0] + p07 * m.elem[1][0] + p10 * m.elem[3][0]);
	mat.elem[1][3] = (p04 * m.elem[0][0] + p09 * m.elem[1][0] + p10 * m.elem[2][0]) - (p05 * m.elem[0][0] + p08 * m.elem[1][0] + p11 * m.elem[2][0]);

	float q00 = m.elem[2][0] * m.elem[3][1];
	float q01 = m.elem[3][0] * m.elem[2][1];
	float q02 = m.elem[1][0] * m.elem[3][1];
	float q03 = m.elem[3][0] * m.elem[1][1];
	float q04 = m.elem[1][0] * m.elem[2][1];
	float q05 = m.elem[2][0] * m.elem[1][1];
	float q06 = m.elem[0][0] * m.elem[3][1];
	float q07 = m.elem[3][0] * m.elem[0][1];
	float q08 = m.elem[0][0] * m.elem[2][1];
	float q09 = m.elem[2][0] * m.elem[0][1];
	float q10 = m.elem[0][0] * m.elem[1][1];
	float q11 = m.elem[1][0] * m.elem[0][1];

	mat.elem[2][0] = (q00 * m.elem[1][3] + q03 * m.elem[2][3] + q04 * m.elem[3][3]) - (q01 * m.elem[1][3] + q02 * m.elem[2][3] + q05 * m.elem[3][3]);
	mat.elem[2][1] = (q01 * m.elem[0][3] + q06 * m.elem[2][3] + q09 * m.elem[3][3]) - (q00 * m.elem[0][3] + q07 * m.elem[2][3] + q08 * m.elem[3][3]);
	mat.elem[2][2] = (q02 * m.elem[0][3] + q07 * m.elem[1][3] + q10 * m.elem[3][3]) - (q03 * m.elem[0][3] + q06 * m.elem[1][3] + q11 * m.elem[3][3]);
	mat.elem[2][3] = (q05 * m.elem[0][3] + q08 * m.elem[1][3] + q11 * m.elem[2][3]) - (q04 * m.elem[0][3] + q09 * m.elem[1][3] + q10 * m.elem[2][3]);
	mat.elem[3][0] = (q02 * m.elem[2][2] + q05 * m.elem[3][2] + q01 * m.elem[1][2]) - (q04 * m.elem[3][2] + q00 * m.elem[1][2] + q03 * m.elem[2][2]);
	mat.elem[3][1] = (q08 * m.elem[3][2] + q00 * m.elem[0][2] + q07 * m.elem[2][2]) - (q06 * m.elem[2][2] + q09 * m.elem[3][2] + q01 * m.elem[0][2]);
	mat.elem[3][2] = (q06 * m.elem[1][2] + q11 * m.elem[3][2] + q03 * m.elem[0][2]) - (q10 * m.elem[3][2] + q02 * m.elem[0][2] + q07 * m.elem[1][2]);
	mat.elem[3][3] = (q10 * m.elem[2][2] + q04 * m.elem[0][2] + q09 * m.elem[1][2]) - (q08 * m.elem[1][2] + q11 * m.elem[2][2] + q05 * m.elem[0][2]);

	return mat * (1.0f / (m.elem[0][0] * mat.elem[0][0] + m.elem[1][0] * mat.elem[0][1] + m.elem[2][0] * mat.elem[0][2] + m.elem[3][0] * mat.elem[0][3]));
}


mat4 rotateX4(const float angle){
	float cosA = cosf(angle), sinA = sinf(angle);

	return mat4(
		1, 0,     0,    0,
		0, cosA, -sinA, 0,
		0, sinA,  cosA, 0,
		0, 0,     0,    1);
}

mat4 rotateY4(const float angle){
	float cosA = cosf(angle), sinA = sinf(angle);

	return mat4(
		cosA, 0, -sinA, 0,
		0,    1,  0,    0,
		sinA, 0,  cosA, 0,
		0,    0,  0,    1);
}

mat4 identity4(){
	return mat4(1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1);
}

mat4 mat4::identity() { return identity4(); }