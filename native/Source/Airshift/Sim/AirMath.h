// Airshift | shared by the UE module, the native flight build and the tests.
// Metres, radians, X forward / Y right / Z up. Positive bank lowers right wing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace air {
inline constexpr double pi = 3.14159265358979323846;
inline constexpr double rad = pi / 180.0;
inline constexpr double dt = 1.0 / 120.0;
constexpr double clamp(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
constexpr double sat(double x) { return clamp(x, 0., 1.); }
constexpr double smooth(double lo, double hi, double x) {
    const double u = sat((x-lo)/(hi-lo));
    return u*u*(3-2*u);
}
struct Vec3 {
    double x=0, y=0, z=0;
    constexpr Vec3 operator+() const { return *this; }
    constexpr Vec3 operator-() const { return {-x,-y,-z}; }
    constexpr Vec3 operator+(Vec3 v) const { return {x+v.x,y+v.y,z+v.z}; }
    constexpr Vec3 operator-(Vec3 v) const { return {x-v.x,y-v.y,z-v.z}; }
    constexpr Vec3 operator*(double a) const { return {x*a,y*a,z*a}; }
    constexpr Vec3 operator/(double a) const { return {x/a,y/a,z/a}; }
    constexpr Vec3& operator+=(Vec3 v) { return *this=*this+v; }
    constexpr Vec3& operator-=(Vec3 v) { return *this=*this-v; }
    constexpr Vec3& operator*=(double a) { return *this=*this*a; }
    constexpr Vec3& operator/=(double a) { return *this=*this/a; }
    constexpr double length2() const { return x*x+y*y+z*z; }
    double length() const { return std::sqrt(length2()); }
    Vec3 unit() const { const double n=length(); return n>1.e-12 ? *this/n : Vec3{}; }
    bool valid() const { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
};
constexpr Vec3 operator*(double a, Vec3 v) { return v*a; }
constexpr double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
constexpr double mix(double a,double b,double t) { return a+(b-a)*t; }
constexpr Vec3 mix(Vec3 a,Vec3 b,double t) { return a+(b-a)*t; }

struct Quat {
    double w=1,x=0,y=0,z=0;
    constexpr Quat conj() const { return {w,-x,-y,-z}; }
    constexpr Quat operator-() const { return {-w,-x,-y,-z}; }
    constexpr Quat operator*(Quat q) const {
        return {w*q.w-x*q.x-y*q.y-z*q.z, w*q.x+x*q.w+y*q.z-z*q.y,
                w*q.y-x*q.z+y*q.w+z*q.x, w*q.z+x*q.y-y*q.x+z*q.w};
    }
    constexpr Quat& operator*=(Quat q) { return *this=*this*q; }
    constexpr double length2() const { return w*w+x*x+y*y+z*z; }
    Quat unit() const {
        const double n=std::sqrt(length2());
        return n>1.e-12 ? Quat{w/n,x/n,y/n,z/n} : Quat{};
    }
    constexpr Vec3 rotate(Vec3 v) const {
        const Vec3 xyz{x,y,z};
        const Vec3 t=2.*cross(xyz,v);
        return v+w*t+cross(xyz,t);
    }
    constexpr Vec3 forward() const { return rotate({1,0,0}); }
    constexpr Vec3 right() const { return rotate({0,1,0}); }
    constexpr Vec3 up() const { return rotate({0,0,1}); }
    static Quat axis(Vec3 a,double angle) {
        if(a.length2()<1.e-24) return {};
        const Vec3 v=a.unit()*std::sin(angle*.5);
        return {std::cos(angle*.5),v.x,v.y,v.z};
    }
    static Quat euler(double yaw,double pitch,double bank) {
        return (axis({0,0,1},yaw)*axis({0,-1,0},pitch)*axis({-1,0,0},bank)).unit();
    }
};
constexpr double dot(Quat a,Quat b) { return a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z; }
inline Quat slerp(Quat a,Quat b,double t) {
    double d=dot(a,b);
    if(d<0.) { b=-b; d=-d; }
    double u=1.-t,v=t;
    if(d<.9995) {
        const double angle=std::acos(d), s=std::sin(angle);
        u=std::sin((1.-t)*angle)/s; v=std::sin(t*angle)/s;
    }
    return Quat{a.w*u+b.w*v,a.x*u+b.x*v,a.y*u+b.y*v,a.z*u+b.z*v}.unit();
}
} // namespace air
