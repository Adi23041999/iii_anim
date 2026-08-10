#pragma once
#include "re/common.h"

// TODO: actually implement this
class CQuaternionPS
{
public:
	float x, y, z, w;
	CQuaternionPS(void) {}
	CQuaternionPS(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}

	float Magnitude(void) const { return sqrt(x*x + y*y + z*z + w*w); }
	float MagnitudeSqr(void) const { return x*x + y*y + z*z + w*w; }
	void Normalise(void);
	void Multiply(const CQuaternionPS &q1, const CQuaternionPS &q2);
	void Invert(void){	// Conjugate would have been a better name
		x = -x;
		y = -y;
		z = -z;
	}

	const CQuaternionPS &operator+=(CQuaternionPS const &right) {
		x += right.x;
		y += right.y;
		z += right.z;
		w += right.w;
		return *this;
	}

	const CQuaternionPS &operator-=(CQuaternionPS const &right) {
		x -= right.x;
		y -= right.y;
		z -= right.z;
		w -= right.w;
		return *this;
	}

	const CQuaternionPS &operator*=(float right) {
		x *= right;
		y *= right;
		z *= right;
		w *= right;
		return *this;
	}

	const CQuaternionPS &operator/=(float right) {
		x /= right;
		y /= right;
		z /= right;
		w /= right;
		return *this;
	}
	
	CQuaternionPS operator-() const {
		return CQuaternionPS(-x, -y, -z, -w);
	}

	void Slerp(const CQuaternionPS &q1, const CQuaternionPS &q2, float theta, float invSin, float t);
	void Get(RwV3d *axis, float *angle);
	void Set(RwV3d *axis, float angle);
	void Get(RwMatrix *matrix);
	void Set(const RwMatrix &matrix);
	void Set(float f1, float f2, float f3);
	void Get(float *f1, float *f2, float *f3);
};

inline float
DotProduct(const CQuaternionPS &q1, const CQuaternionPS &q2)
{
	return q1.x*q2.x + q1.y*q2.y + q1.z*q2.z + q1.w*q2.w;
}

inline CQuaternionPS operator+(const CQuaternionPS &left, const CQuaternionPS &right)
{
	return CQuaternionPS(left.x + right.x, left.y + right.y, left.z + right.z, left.w + right.w);
}

inline CQuaternionPS operator-(const CQuaternionPS &left, const CQuaternionPS &right)
{
	return CQuaternionPS(left.x - right.x, left.y - right.y, left.z - right.z, left.w - right.w);
}

inline CQuaternionPS operator*(const CQuaternionPS &left, float right)
{
	return CQuaternionPS(left.x * right, left.y * right, left.z * right, left.w * right);
}

inline CQuaternionPS operator*(float left, const CQuaternionPS &right)
{
	return CQuaternionPS(left * right.x, left * right.y, left * right.z, left * right.w);
}

inline CQuaternionPS operator/(const CQuaternionPS &left, float right)
{
	return CQuaternionPS(left.x / right, left.y / right, left.z / right, left.w / right);
}
