// ============================================================================
//  Complex.h — Nombres complexes pour Metal Shading Language (MSL)
// ============================================================================
//
//  Utilisation :
//
//      #include "Complex.h"
//      using namespace metal;
//      using namespace cx;          // optionnel, sinon préfixer par cx::
//
//      kernel void julia(texture2d<float, access::write> out [[texture(0)]],
//                        uint2 gid [[thread_position_in_grid]])
//      {
//          cfloat z = cfloat(float(gid.x) / 512.0 - 1.0,
//                            float(gid.y) / 512.0 - 1.0);
//          const cfloat c = cfloat(-0.8, 0.156);
//          int n = 0;
//          for (; n < 100 && norm(z) < 4.0; ++n)
//              z = z * z + c;
//          out.write(float4(float(n) / 100.0), gid);
//      }
//
//  Types :
//      cx::complex<T>   générique (T = float ou half)
//      cx::cfloat       complex<float>
//      cx::chalf        complex<half>
//
//  Notes importantes :
//   - Disposition mémoire = { re, im } : identique à float2 / SIMD2<Float>
//     côté Swift/CPU, donc compatible avec un MTLBuffer de float2.
//   - Toutes les fonctions prennent leurs arguments PAR VALEUR. Avec MSL, les
//     méthodes appelées directement sur un objet situé en mémoire `device`
//     ou `threadgroup` posent des problèmes d'address space ; copiez donc
//     d'abord en local :   cfloat z = buffer[i];
//   - Les fonctions sont dans le namespace cx (pour ne pas entrer en conflit
//     avec metal::abs, metal::exp, metal::pow, etc.). Les opérateurs sont
//     trouvés automatiquement par ADL.
// ============================================================================

#ifndef METAL_COMPLEX_H
#define METAL_COMPLEX_H

#include <metal_stdlib>

namespace cx {

namespace detail {
    // Empêche la déduction de T sur l'argument scalaire, afin que
    // `2 * z` ou `z + 1` compilent même si le littéral est un int.
    template <typename T> struct identity { typedef T type; };
}
#define CX_SCALAR(T) typename detail::identity<T>::type

// ----------------------------------------------------------------------------
//  Type complexe
// ----------------------------------------------------------------------------
template <typename T>
struct complex {
    T re;
    T im;

    constexpr complex() : re(T(0)), im(T(0)) {}
    constexpr complex(T r) : re(r), im(T(0)) {}
    constexpr complex(T r, T i) : re(r), im(i) {}
    constexpr explicit complex(metal::vec<T, 2> v) : re(v.x), im(v.y) {}

    // Conversion vers vec<T,2> (x = partie réelle, y = partie imaginaire)
    constexpr metal::vec<T, 2> to_vec() const { return metal::vec<T, 2>(re, im); }
};

typedef complex<float> cfloat;
typedef complex<half>  chalf;

// ----------------------------------------------------------------------------
//  Constructeurs / constantes
// ----------------------------------------------------------------------------
template <typename T>
METAL_FUNC complex<T> make_complex(T re, T im) { return complex<T>(re, im); }

// Unité imaginaire : cx::I<float>()  (ou cfloat(0, 1))
template <typename T>
METAL_FUNC complex<T> I() { return complex<T>(T(0), T(1)); }

// Construit r * (cos θ + i sin θ)
template <typename T>
METAL_FUNC complex<T> polar(T r, T theta) {
    return complex<T>(r * metal::cos(theta), r * metal::sin(theta));
}

// e^{iθ}
template <typename T>
METAL_FUNC complex<T> cis(T theta) {
    return complex<T>(metal::cos(theta), metal::sin(theta));
}

// ----------------------------------------------------------------------------
//  Accesseurs & propriétés de base
// ----------------------------------------------------------------------------
template <typename T> METAL_FUNC T real(complex<T> z) { return z.re; }
template <typename T> METAL_FUNC T imag(complex<T> z) { return z.im; }

// Conjugué
template <typename T>
METAL_FUNC complex<T> conj(complex<T> z) { return complex<T>(z.re, -z.im); }

// |z|² (pas de racine carrée : à préférer pour les tests d'échappement)
template <typename T>
METAL_FUNC T norm(complex<T> z) { return z.re * z.re + z.im * z.im; }

// |z|
template <typename T>
METAL_FUNC T abs(complex<T> z) { return metal::length(metal::vec<T, 2>(z.re, z.im)); }

// Argument, dans ]-π, π]
template <typename T>
METAL_FUNC T arg(complex<T> z) { return metal::atan2(z.im, z.re); }

// Produit scalaire réel : Re(a * conj(b))
template <typename T>
METAL_FUNC T dot(complex<T> a, complex<T> b) { return a.re * b.re + a.im * b.im; }

// Multiplication par i (rotation de +90°) et par -i
template <typename T>
METAL_FUNC complex<T> mul_i(complex<T> z)  { return complex<T>(-z.im,  z.re); }
template <typename T>
METAL_FUNC complex<T> mul_mi(complex<T> z) { return complex<T>( z.im, -z.re); }

// Test sur les valeurs spéciales
template <typename T>
METAL_FUNC bool isnan(complex<T> z)    { return metal::isnan(z.re)    || metal::isnan(z.im); }
template <typename T>
METAL_FUNC bool isinf(complex<T> z)    { return metal::isinf(z.re)    || metal::isinf(z.im); }
template <typename T>
METAL_FUNC bool isfinite(complex<T> z) { return metal::isfinite(z.re) && metal::isfinite(z.im); }

// ----------------------------------------------------------------------------
//  Opérateurs arithmétiques
// ----------------------------------------------------------------------------

// --- unaires ---
template <typename T>
METAL_FUNC complex<T> operator+(complex<T> z) { return z; }
template <typename T>
METAL_FUNC complex<T> operator-(complex<T> z) { return complex<T>(-z.re, -z.im); }

// --- addition ---
template <typename T>
METAL_FUNC complex<T> operator+(complex<T> a, complex<T> b) {
    return complex<T>(a.re + b.re, a.im + b.im);
}
template <typename T>
METAL_FUNC complex<T> operator+(complex<T> a, CX_SCALAR(T) s) {
    return complex<T>(a.re + s, a.im);
}
template <typename T>
METAL_FUNC complex<T> operator+(CX_SCALAR(T) s, complex<T> a) {
    return complex<T>(s + a.re, a.im);
}

// --- soustraction ---
template <typename T>
METAL_FUNC complex<T> operator-(complex<T> a, complex<T> b) {
    return complex<T>(a.re - b.re, a.im - b.im);
}
template <typename T>
METAL_FUNC complex<T> operator-(complex<T> a, CX_SCALAR(T) s) {
    return complex<T>(a.re - s, a.im);
}
template <typename T>
METAL_FUNC complex<T> operator-(CX_SCALAR(T) s, complex<T> a) {
    return complex<T>(s - a.re, -a.im);
}

// --- multiplication ---
template <typename T>
METAL_FUNC complex<T> operator*(complex<T> a, complex<T> b) {
    return complex<T>(a.re * b.re - a.im * b.im,
                      a.re * b.im + a.im * b.re);
}
template <typename T>
METAL_FUNC complex<T> operator*(complex<T> a, CX_SCALAR(T) s) {
    return complex<T>(a.re * s, a.im * s);
}
template <typename T>
METAL_FUNC complex<T> operator*(CX_SCALAR(T) s, complex<T> a) {
    return complex<T>(s * a.re, s * a.im);
}

// --- division (algorithme de Smith : évite les débordements intermédiaires,
//     important notamment en half) ---
template <typename T>
METAL_FUNC complex<T> operator/(complex<T> a, complex<T> b) {
    if (metal::abs(b.re) >= metal::abs(b.im)) {
        T r = b.im / b.re;
        T d = b.re + b.im * r;
        return complex<T>((a.re + a.im * r) / d,
                          (a.im - a.re * r) / d);
    } else {
        T r = b.re / b.im;
        T d = b.re * r + b.im;
        return complex<T>((a.re * r + a.im) / d,
                          (a.im * r - a.re) / d);
    }
}
template <typename T>
METAL_FUNC complex<T> operator/(complex<T> a, CX_SCALAR(T) s) {
    return complex<T>(a.re / s, a.im / s);
}
template <typename T>
METAL_FUNC complex<T> operator/(CX_SCALAR(T) s, complex<T> a) {
    return complex<T>(s) / a;
}

// --- affectations composées ---
template <typename T>
METAL_FUNC thread complex<T>& operator+=(thread complex<T>& a, complex<T> b) { a = a + b; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator-=(thread complex<T>& a, complex<T> b) { a = a - b; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator*=(thread complex<T>& a, complex<T> b) { a = a * b; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator/=(thread complex<T>& a, complex<T> b) { a = a / b; return a; }

template <typename T>
METAL_FUNC thread complex<T>& operator+=(thread complex<T>& a, CX_SCALAR(T) s) { a.re += s; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator-=(thread complex<T>& a, CX_SCALAR(T) s) { a.re -= s; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator*=(thread complex<T>& a, CX_SCALAR(T) s) { a.re *= s; a.im *= s; return a; }
template <typename T>
METAL_FUNC thread complex<T>& operator/=(thread complex<T>& a, CX_SCALAR(T) s) { a.re /= s; a.im /= s; return a; }

// --- comparaisons ---
template <typename T>
METAL_FUNC bool operator==(complex<T> a, complex<T> b) { return a.re == b.re && a.im == b.im; }
template <typename T>
METAL_FUNC bool operator!=(complex<T> a, complex<T> b) { return !(a == b); }

// ----------------------------------------------------------------------------
//  Fonctions utilitaires algébriques
// ----------------------------------------------------------------------------

// z²  (plus rapide que z * z)
template <typename T>
METAL_FUNC complex<T> sqr(complex<T> z) {
    return complex<T>(z.re * z.re - z.im * z.im, T(2) * z.re * z.im);
}

// 1 / z
template <typename T>
METAL_FUNC complex<T> reciprocal(complex<T> z) {
    return complex<T>(T(1)) / z;
}

// Interpolation linéaire : a + (b - a) * t
template <typename T>
METAL_FUNC complex<T> mix(complex<T> a, complex<T> b, T t) {
    return a + (b - a) * t;
}

// Rotation de z d'un angle θ (radians) autour de l'origine
template <typename T>
METAL_FUNC complex<T> rotate(complex<T> z, T theta) {
    return z * cis<T>(theta);
}

// Puissance entière (exponentiation rapide, exacte pour n petit, sans log/exp)
template <typename T>
METAL_FUNC complex<T> powi(complex<T> z, int n) {
    bool neg = n < 0;
    uint e = uint(neg ? -n : n);
    complex<T> result(T(1));
    complex<T> base = z;
    while (e != 0u) {
        if (e & 1u) result = result * base;
        base = sqr(base);
        e >>= 1u;
    }
    return neg ? reciprocal(result) : result;
}

// ----------------------------------------------------------------------------
//  Exponentielle, logarithme, puissances, racine
// ----------------------------------------------------------------------------

// e^z
template <typename T>
METAL_FUNC complex<T> exp(complex<T> z) {
    T e = metal::exp(z.re);
    return complex<T>(e * metal::cos(z.im), e * metal::sin(z.im));
}

// Logarithme principal : ln|z| + i·arg(z)
template <typename T>
METAL_FUNC complex<T> log(complex<T> z) {
    return complex<T>(metal::log(abs(z)), arg(z));
}

// Logarithme en base 10
template <typename T>
METAL_FUNC complex<T> log10(complex<T> z) {
    return log(z) / T(2.302585092994046);
}

// Racine carrée principale (partie réelle ≥ 0), formule numériquement stable
template <typename T>
METAL_FUNC complex<T> sqrt(complex<T> z) {
    T r = abs(z);
    if (r == T(0)) return complex<T>(T(0));
    T t = metal::sqrt((r + metal::abs(z.re)) * T(0.5));
    if (z.re >= T(0)) {
        return complex<T>(t, z.im / (T(2) * t));
    } else {
        return complex<T>(metal::abs(z.im) / (T(2) * t),
                          metal::copysign(t, z.im));
    }
}

// z^w  (z et w complexes) — branche principale
template <typename T>
METAL_FUNC complex<T> pow(complex<T> z, complex<T> w) {
    if (z.re == T(0) && z.im == T(0)) {
        return (w.re == T(0) && w.im == T(0)) ? complex<T>(T(1)) : complex<T>(T(0));
    }
    return exp(w * log(z));
}

// z^x  (exposant réel)
template <typename T>
METAL_FUNC complex<T> pow(complex<T> z, CX_SCALAR(T) x) {
    T r = abs(z);
    if (r == T(0)) return complex<T>(x == T(0) ? T(1) : T(0));
    T rho = metal::pow(r, x);
    T phi = arg(z) * x;
    return complex<T>(rho * metal::cos(phi), rho * metal::sin(phi));
}

// x^z  (base réelle > 0)
template <typename T>
METAL_FUNC complex<T> pow(CX_SCALAR(T) x, complex<T> z) {
    return pow(complex<T>(x), z);
}

// ----------------------------------------------------------------------------
//  Trigonométrie
// ----------------------------------------------------------------------------
template <typename T>
METAL_FUNC complex<T> sin(complex<T> z) {
    return complex<T>(metal::sin(z.re) * metal::cosh(z.im),
                      metal::cos(z.re) * metal::sinh(z.im));
}

template <typename T>
METAL_FUNC complex<T> cos(complex<T> z) {
    return complex<T>( metal::cos(z.re) * metal::cosh(z.im),
                      -metal::sin(z.re) * metal::sinh(z.im));
}

template <typename T>
METAL_FUNC complex<T> tan(complex<T> z) {
    return sin(z) / cos(z);
}

// ----------------------------------------------------------------------------
//  Fonctions hyperboliques
// ----------------------------------------------------------------------------
template <typename T>
METAL_FUNC complex<T> sinh(complex<T> z) {
    return complex<T>(metal::sinh(z.re) * metal::cos(z.im),
                      metal::cosh(z.re) * metal::sin(z.im));
}

template <typename T>
METAL_FUNC complex<T> cosh(complex<T> z) {
    return complex<T>(metal::cosh(z.re) * metal::cos(z.im),
                      metal::sinh(z.re) * metal::sin(z.im));
}

template <typename T>
METAL_FUNC complex<T> tanh(complex<T> z) {
    return sinh(z) / cosh(z);
}

// ----------------------------------------------------------------------------
//  Fonctions inverses (branches principales)
// ----------------------------------------------------------------------------

// asin(z) = -i · ln( i·z + √(1 − z²) )
template <typename T>
METAL_FUNC complex<T> asin(complex<T> z) {
    complex<T> w = log(mul_i(z) + sqrt(complex<T>(T(1)) - sqr(z)));
    return mul_mi(w);
}

// acos(z) = π/2 − asin(z)
template <typename T>
METAL_FUNC complex<T> acos(complex<T> z) {
    return complex<T>(T(1.5707963267948966)) - asin(z);
}

// atan(z) = (i/2) · [ ln(1 − i·z) − ln(1 + i·z) ]
template <typename T>
METAL_FUNC complex<T> atan(complex<T> z) {
    complex<T> iz = mul_i(z);
    complex<T> d = log(complex<T>(T(1)) - iz) - log(complex<T>(T(1)) + iz);
    return mul_i(d) * T(0.5);
}

// asinh(z) = ln( z + √(z² + 1) )
template <typename T>
METAL_FUNC complex<T> asinh(complex<T> z) {
    return log(z + sqrt(sqr(z) + T(1)));
}

// acosh(z) = ln( z + √(z+1)·√(z−1) )
template <typename T>
METAL_FUNC complex<T> acosh(complex<T> z) {
    return log(z + sqrt(z + T(1)) * sqrt(z - T(1)));
}

// atanh(z) = ½ · [ ln(1 + z) − ln(1 − z) ]
template <typename T>
METAL_FUNC complex<T> atanh(complex<T> z) {
    return (log(T(1) + z) - log(T(1) - z)) * T(0.5);
}

// ----------------------------------------------------------------------------
//  Transformations utiles en rendu (fractales, domain coloring, etc.)
// ----------------------------------------------------------------------------

// Transformation de Möbius : (a·z + b) / (c·z + d)
template <typename T>
METAL_FUNC complex<T> mobius(complex<T> z,
                             complex<T> a, complex<T> b,
                             complex<T> c, complex<T> d) {
    return (a * z + b) / (c * z + d);
}

// Inversion de cercle : z ↦ 1 / conj(z)
template <typename T>
METAL_FUNC complex<T> inversion(complex<T> z) {
    T n = norm(z);
    return complex<T>(z.re / n, z.im / n);
}

// Teinte (0…1) à partir de l'argument — pratique pour le « domain coloring »
template <typename T>
METAL_FUNC T hue(complex<T> z) {
    return arg(z) * T(0.15915494309189535) + T(0.5);   // 1 / (2π)
}

#undef CX_SCALAR

} // namespace cx

#endif // METAL_COMPLEX_H
