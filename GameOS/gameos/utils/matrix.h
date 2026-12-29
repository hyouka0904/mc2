#ifndef INCLUDED_MATH_H
#define INCLUDED_MATH_H

// remove those 3
float dot(float (&v1)[3], float (&v2)[3]);

int glu_InvertMatrixf(const float m[16], float invOut[16]);

#endif // INCLUDED_MATH_H
