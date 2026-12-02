# MetalComplex

[English](README.md) | Français

Une bibliothèque **header-only** de nombres complexes pour le **Metal Shading Language (MSL)**.

Metal ne fournit pas de type complexe natif ni de `std::complex` (la bibliothèque standard C++ n'est pas disponible dans les shaders). `MetalComplex` comble ce manque avec un type générique `cx::complex<T>`, tous les opérateurs arithmétiques et les fonctions usuelles (exponentielle, logarithme, puissances, trigonométrie, hyperboliques et leurs inverses).

Typiquement utile pour : fractales (Mandelbrot, Julia, Newton…), *domain coloring*, FFT, traitement du signal, simulation quantique ou ondulatoire sur GPU, transformations conformes.

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Installation](#installation)
- [Démarrage rapide](#démarrage-rapide)
- [Exemples](#exemples)
- [Exemple complet en Swift](#exemple-complet-en-swift)
- [Référence de l'API](#référence-de-lapi)
- [Notes et limitations](#notes-et-limitations)
- [Compatibilité mémoire CPU ↔ GPU](#compatibilité-mémoire-cpu--gpu)
- [Contribuer](#contribuer)
- [Licence](#licence)

## Fonctionnalités

- Un seul fichier : `Complex.h`
- Type générique `cx::complex<T>` pour `float` et `half` (alias `cfloat` et `chalf`)
- Opérateurs `+ - * /` entre complexes, et entre complexe et scalaire (dans les deux sens)
- Affectations composées (`+=`, `-=`, `*=`, `/=`) et comparaisons (`==`, `!=`)
- Division robuste (algorithme de Smith), utile en `half` où le dépassement de capacité arrive vite
- Racine carrée principale numériquement stable
- Fonctions élémentaires complètes : `exp`, `log`, `pow`, `sin`, `cos`, `tan`, `sinh`, `cosh`, `tanh`, `asin`, `acos`, `atan`, `asinh`, `acosh`, `atanh`
- Utilitaires de rendu : `mobius`, `inversion`, `hue`, `rotate`, `mix`
- Aucun conflit avec `metal::*` : tout vit dans le namespace `cx`

## Installation

1. Copiez `Complex.h` dans votre projet (Xcode, Swift Package, etc.).
2. Incluez-le depuis vos fichiers `.metal` :

```cpp
#include <metal_stdlib>
#include "Complex.h"

using namespace metal;
using namespace cx;   // optionnel, sinon préfixez par cx::
```

> Dans un projet Xcode, vérifiez que le dossier contenant `Complex.h` est accessible au compilateur Metal
> (*Build Settings → Metal Compiler → Header Search Paths*), ou placez simplement le fichier à côté de vos `.metal`.

## Démarrage rapide

```cpp
cfloat a(1.0f, 2.0f);        // 1 + 2i
cfloat b = cfloat(0.5f);     // 0.5 + 0i

cfloat c = a * b + 3.0f;     // opérateurs
float  r = abs(c);           // module |c|
float  t = arg(c);           // argument
cfloat e = exp(c);           // e^c
cfloat s = sqrt(c);          // racine carrée principale
cfloat p = pow(a, 2.5f);     // puissance réelle
cfloat q = powi(a, -3);      // puissance entière (rapide)
```

## Exemples

### Ensemble de Mandelbrot

```cpp
#include <metal_stdlib>
#include "Complex.h"
using namespace metal;
using namespace cx;

kernel void mandelbrot(texture2d<float, access::write> out [[texture(0)]],
                       uint2 gid [[thread_position_in_grid]])
{
    float2 size = float2(out.get_width(), out.get_height());
    float2 uv   = (float2(gid) / size) * float2(3.5f, 2.0f) - float2(2.5f, 1.0f);

    cfloat c(uv.x, uv.y);
    cfloat z;                          // 0 + 0i
    int n = 0;
    for (; n < 200 && norm(z) < 4.0f; ++n)
        z = sqr(z) + c;

    out.write(float4(float3(float(n) / 200.0f), 1.0f), gid);
}
```

### Ensemble de Julia

```cpp
const cfloat c(-0.8f, 0.156f);
cfloat z(uv.x, uv.y);
int n = 0;
for (; n < 150 && norm(z) < 4.0f; ++n)
    z = z * z + c;
```

### Lecture depuis un buffer

```cpp
kernel void apply_exp(device const cfloat* in  [[buffer(0)]],
                      device       cfloat* out [[buffer(1)]],
                      uint i [[thread_position_in_grid]])
{
    cfloat z = in[i];      // copie locale d'abord (voir « Notes »)
    out[i] = exp(z);
}
```

### Domain coloring

```cpp
cfloat z(uv.x, uv.y);
cfloat w = (sqr(z) - 1.0f) / (sqr(z) + cfloat(0.0f, 1.0f));   // f(z) quelconque

float h = hue(w);                       // 0…1, d'après l'argument
float v = 1.0f - 1.0f / (1.0f + abs(w)); // luminosité d'après le module
// … convertissez (h, 1, v) en RGB avec votre fonction HSV favorite
```

## Exemple complet en Swift

Le dossier [`Examples/SwiftDemo`](Examples/SwiftDemo) contient un programme macOS en ligne de commande, construit avec Swift Package Manager, qui pilote la bibliothèque depuis Swift. Il :

1. compile les shaders à l'exécution (il concatène `Complex.h` et `Fractals.metal`, aucun projet Xcode n'est donc nécessaire) ;
2. lance un **auto-test** qui envoie 65 536 nombres complexes aléatoires au GPU, calcule `exp`, `sqrt` et une division, puis compare les résultats à une référence CPU, ce qui valide aussi la compatibilité mémoire `SIMD2<Float>` ↔ `cfloat` ;
3. génère trois images de 1280×800 au format PNG : l'**ensemble de Mandelbrot**, un **ensemble de Julia** et un **domain coloring** d'une fraction rationnelle.

```text
Examples/SwiftDemo/
├── Package.swift
└── Sources/MetalComplexDemo/
    ├── main.swift
    └── Shaders/
        ├── Complex.h        ← copie du header de la bibliothèque
        └── Fractals.metal
```

Lancement (macOS 11+, Xcode ou les outils en ligne de commande, un Mac compatible Metal) :

```sh
cd Examples/SwiftDemo
swift run -c release MetalComplexDemo ./output
```

Sortie attendue :

```text
GPU: Apple M1
Self-test (65536 values): max relative error  exp = …  sqrt = …  div = …  -> OK
Wrote ./output/mandelbrot.png
Wrote ./output/julia.png
Wrote ./output/domain_coloring.png
```

> La copie de `Complex.h` dans `Shaders/` doit rester synchronisée avec celle de la racine. Dans une vraie application Xcode, rien de tout cela n'est nécessaire : ajoutez `Complex.h` et vos fichiers `.metal` à la cible, et Xcode les compile dans la bibliothèque par défaut.

## Référence de l'API

Toutes les fonctions sont dans le namespace `cx` et prennent leurs arguments **par valeur**.
`T` désigne `float` ou `half`.

### Types et constructeurs

| Élément | Description |
|---|---|
| `complex<T>` | Structure `{ T re; T im; }` |
| `cfloat`, `chalf` | Alias de `complex<float>` et `complex<half>` |
| `complex<T>()` | Zéro |
| `complex<T>(r)` | Complexe réel pur `r + 0i` |
| `complex<T>(r, i)` | `r + i·i` |
| `complex<T>(vec<T,2>)` | Depuis un vecteur (`x` = réel, `y` = imaginaire), constructeur `explicit` |
| `z.to_vec()` | Vers `vec<T,2>` |
| `make_complex(r, i)` | Équivalent fonctionnel du constructeur |
| `I<T>()` | L'unité imaginaire `i` |
| `polar(r, θ)` | `r·(cos θ + i·sin θ)` |
| `cis(θ)` | `e^{iθ}` |

### Propriétés

| Fonction | Résultat |
|---|---|
| `real(z)`, `imag(z)` | Parties réelle et imaginaire |
| `conj(z)` | Conjugué |
| `norm(z)` | `|z|²` (sans racine : à préférer pour les tests d'échappement) |
| `abs(z)` | `|z|` |
| `arg(z)` | Argument dans `]-π, π]` |
| `dot(a, b)` | `Re(a · conj(b))` |
| `isnan(z)`, `isinf(z)`, `isfinite(z)` | Tests sur les valeurs spéciales |

### Arithmétique

| Fonction / opérateur | Résultat |
|---|---|
| `+ - * /` | Complexe ⊕ complexe, complexe ⊕ scalaire, scalaire ⊕ complexe |
| `-z`, `+z` | Opposé, identité |
| `+= -= *= /=` | Affectations composées (complexe ou scalaire) |
| `== !=` | Comparaisons exactes |
| `sqr(z)` | `z²` |
| `reciprocal(z)` | `1 / z` |
| `mul_i(z)`, `mul_mi(z)` | Multiplication par `i` et par `-i` |
| `powi(z, n)` | `zⁿ`, `n` entier (négatif accepté) |
| `mix(a, b, t)` | Interpolation linéaire |
| `rotate(z, θ)` | Rotation de `z` de `θ` radians |

### Fonctions élémentaires

| Famille | Fonctions |
|---|---|
| Exponentielle et logarithme | `exp`, `log`, `log10` |
| Puissances et racine | `sqrt`, `pow(z, w)`, `pow(z, x)`, `pow(x, z)` |
| Trigonométrie | `sin`, `cos`, `tan` |
| Hyperboliques | `sinh`, `cosh`, `tanh` |
| Inverses trigonométriques | `asin`, `acos`, `atan` |
| Inverses hyperboliques | `asinh`, `acosh`, `atanh` |

Toutes les fonctions multivaluées (`log`, `sqrt`, `pow`, fonctions inverses) renvoient la **branche principale**.

### Transformations

| Fonction | Résultat |
|---|---|
| `mobius(z, a, b, c, d)` | `(a·z + b) / (c·z + d)` |
| `inversion(z)` | `1 / conj(z)` (inversion par rapport au cercle unité) |
| `hue(z)` | `arg(z)` normalisé dans `[0, 1]`, pour le *domain coloring* |

## Notes et limitations

- **Address spaces.** MSL gère mal les méthodes appelées sur des objets situés en mémoire `device` ou `threadgroup`. C'est pourquoi toutes les fonctions prennent leurs arguments par valeur : copiez toujours dans une variable locale (`cfloat z = buffer[i];`) avant de calculer. Les opérateurs d'affectation composée exigent un `thread complex<T>&`.
- **Précision.** `half` offre peu de dynamique (max ≈ 65 504) : `norm(z)` y déborde dès que `|z| > 255`. Préférez `float` pour les itérations de fractales profondes.
- **Pas de `double`.** Metal ne supporte pas `double` ; seuls `float` et `half` sont pris en charge. Pensez aux suffixes `f` sur les littéraux (`4.0f`).
- **Cas particuliers.** `pow(0, w)` renvoie `0`, sauf `0⁰ = 1`. Les valeurs hors du domaine (par exemple `log(0)`) donnent `-inf` ou `NaN` selon la partie concernée, comme en virgule flottante classique.
- **Pas de `std::`.** Les fonctions de `<complex>` ne sont évidemment pas disponibles ; cette bibliothèque en reproduit l'esprit, pas l'API exacte (par exemple `cx::abs` plutôt que `std::abs`).

## Compatibilité mémoire CPU ↔ GPU

`cx::complex<T>` est une structure de deux `T` consécutifs sans padding, avec la partie réelle en premier. Elle est donc binaire-compatible avec :

- `float2` / `half2` côté Metal ;
- `SIMD2<Float>` / `SIMD2<Float16>` côté Swift ;
- `simd_float2` côté Objective-C / C.

Un `MTLBuffer` rempli de `SIMD2<Float>` peut donc être lu directement comme `device const cfloat*` dans un kernel (c'est exactement ce que fait l'exemple Swift ci-dessus).

## Contribuer

Les issues et pull requests sont les bienvenues. Pour un bug de compilation, merci d'indiquer :

- la version de Xcode et du SDK utilisés ;
- la plateforme cible (macOS, iOS, tvOS, visionOS) et la version de MSL ;
- le message d'erreur complet du compilateur Metal.

## Licence

À définir par l'auteur (MIT est un choix courant pour ce type de bibliothèque). Ajoutez un fichier `LICENSE` à la racine du dépôt et remplacez cette section.
