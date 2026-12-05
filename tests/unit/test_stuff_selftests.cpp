// SPDX-License-Identifier: GPL-3.0-only
// Runs the self-tests that ship with the original Stuff library
// (mclib/stuff/*_test.cpp). They were compiled into the game but never
// executed; each TestClass() returns false on the first failed assumption.
//
// Only tests with real assertions are listed; the ones the original authors
// stubbed out (Matrix4D, AffineMatrix4D, Ray3D, ...) would pass vacuously,
// and UnitQuaternion::TestClass() is compiled out and always returns false,
// so it is replaced by quaternion_matrix_roundtrip below.

#include "mc2test.h"

#include "stuff/stuffheaders.hpp"

#include "toolos.hpp"

#include <cstring>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

bool gos_WildcardMatch(char const* pattern, char const* name);

using namespace Stuff;

namespace {
// Stuff's container classes allocate through registered class data, so the
// library has to be initialized once before any self-test runs.
// The file self-tests write into the current folder, so they run in a fresh
// one under the temp folder.
struct StuffLibrary {
    std::filesystem::path dir;
    StuffLibrary()
    {
        dir = std::filesystem::temp_directory_path() / "mc2_unit_stuff";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        std::filesystem::current_path(dir);
        Stuff::InitializeClasses();
    }
};
void ensureInitialized() { static StuffLibrary lib; }
}

#define STUFF_SELFTEST(Class)                \
    TEST(stuff_##Class)                      \
    {                                        \
        ensureInitialized();                 \
        CHECK(Class::TestClass());           \
    }

// Self-tests that return nothing: they check with Verify / Test_Assumption
// (fatal in Debug builds), so running them to the end is the test.
#define STUFF_SELFTEST_VOID(Class)           \
    TEST(stuff_##Class)                      \
    {                                        \
        ensureInitialized();                 \
        Class::TestClass();                  \
        CHECK(true);                         \
    }

// math
STUFF_SELFTEST(Radian)
STUFF_SELFTEST(Degree)
STUFF_SELFTEST(SinCosPair)
STUFF_SELFTEST(Point3D)
STUFF_SELFTEST(Vector3D)
STUFF_SELFTEST(Vector4D)
STUFF_SELFTEST(UnitVector3D)
STUFF_SELFTEST(EulerAngles)
STUFF_SELFTEST(Origin3D)
STUFF_SELFTEST(Random)

// containers and streams
STUFF_SELFTEST(Hash)
STUFF_SELFTEST(MemoryStream)
STUFF_SELFTEST(Chain)
STUFF_SELFTEST_VOID(SafeChain)
STUFF_SELFTEST(SortedChain)
STUFF_SELFTEST(Table)
STUFF_SELFTEST_VOID(Tree)
STUFF_SELFTEST(MString)
STUFF_SELFTEST(NotationFile)
STUFF_SELFTEST(FileStream)

// The original LinearMatrix4D / AffineMatrix4D self-tests are stubs that
// return false; these check what the game relies on instead.
namespace {
AffineMatrix4D poseMatrix(float yaw, float pitch, float roll, float x, float y, float z)
{
    AffineMatrix4D m(true);
    m.BuildRotation(YawPitchRoll(Radian(yaw), Radian(pitch), Radian(roll)));
    m.BuildTranslation(Point3D(x, y, z));
    return m;
}
}

TEST(stuff_affine_matrix_inverse)
{
    ensureInitialized();
    const float poses[][6] = {
        {0.f, 0.f, 0.f, 0.f, 0.f, 0.f},
        {0.7f, 0.f, 0.f, 10.f, -3.f, 250.f},
        {-1.9f, 0.4f, 1.1f, -512.f, 64.f, 7.5f},
        {3.0f, -1.2f, -2.2f, 1.f, 2.f, 3.f},
    };
    for (auto& p : poses) {
        AffineMatrix4D m = poseMatrix(p[0], p[1], p[2], p[3], p[4], p[5]);
        AffineMatrix4D inv;
        inv.Invert(m);
        AffineMatrix4D prod;
        prod.Multiply(m, inv);
        CHECK(Close_Enough(prod, AffineMatrix4D::Identity, 1e-4f));

        // A point taken there and back lands where it started.
        Point3D start(12.f, -40.f, 3.5f), there, back;
        there.Multiply(start, m);
        back.Multiply(there, inv);
        CHECK(Close_Enough(start, back, 1e-3f));
    }
}

TEST(stuff_linear_matrix_inverse_matches_affine)
{
    ensureInitialized();
    // LinearMatrix4D::Invert takes the rotation-only shortcut; it must agree
    // with the general affine inverse.
    LinearMatrix4D m(true);
    m.BuildRotation(YawPitchRoll(Radian(1.3f), Radian(-0.6f), Radian(0.25f)));
    m.BuildTranslation(Point3D(100.f, -20.f, 5.f));
    LinearMatrix4D fast;
    fast.Invert(m);
    AffineMatrix4D slow;
    slow.Invert(static_cast<const AffineMatrix4D&>(m));
    CHECK(Close_Enough(static_cast<const AffineMatrix4D&>(fast), slow, 1e-4f));

    // A rotation keeps lengths.
    Vector3D v(3.f, -4.f, 12.f), r;
    r.Multiply(v, m);
    CHECK(std::fabs(r.GetLength() - 13.f) < 1e-3f);
}

// Replacement for the compiled-out UnitQuaternion self-test: converting a
// rotation quaternion to a matrix and back must give the same rotation
// (q and -q describe the same rotation).
TEST(stuff_quaternion_matrix_roundtrip)
{
    ensureInitialized();
    const float axes[][3] = {{1,0,0}, {0,1,0}, {0,0,1}, {0.267261f,0.534522f,0.801784f}};
    const float angles[] = {0.3f, 1.2f, -2.5f, 3.0f};
    for (size_t a = 0; a < sizeof(axes)/sizeof(axes[0]); ++a) {
        for (size_t k = 0; k < sizeof(angles)/sizeof(angles[0]); ++k) {
            SinCosPair sc;
            sc = Radian(angles[k] * 0.5f);
            const UnitQuaternion q(axes[a][0]*sc.sine, axes[a][1]*sc.sine, axes[a][2]*sc.sine, sc.cosine);

            LinearMatrix4D m(true);
            m = q;
            UnitQuaternion back;
            back = m;

            float same = 0, flipped = 0;
            for (int i = 0; i < 4; ++i) {
                same = std::max(same, std::fabs(back[i] - q[i]));
                flipped = std::max(flipped, std::fabs(back[i] + q[i]));
            }
            CHECK(std::min(same, flipped) < 1e-4f);
        }
    }
}

// GameOS file calls behind FileStream, NotationFile and Database.
TEST(gos_wildcard_match)
{
    CHECK(gos_WildcardMatch("*.*", "readme"));
    CHECK(gos_WildcardMatch("*.fit", "MECH.FIT"));
    CHECK(gos_WildcardMatch("m?ch*.f*", "mech01.fit"));
    CHECK(!gos_WildcardMatch("*.fit", "mech.fst"));
    CHECK(!gos_WildcardMatch("a?", "a"));
    CHECK(gos_WildcardMatch("*", ""));
}

TEST(gos_file_calls)
{
    ensureInitialized();
    CHECK(gos_CreateDirectory("fio\\sub\\deep"));
    CHECK(gos_DoesFileExist("fio\\sub"));
    CHECK(!gos_DoesFileExist("fio\\missing.txt"));

    const char text[] = "hello mech";
    for (const char* name : {"fio\\a.txt", "fio\\B.TXT", "fio\\c.dat"}) {
        HGOSFILE f;
        gos_OpenFile(&f, name, READWRITE);
        CHECK(gos_WriteFile(f, text, sizeof(text) - 1) == sizeof(text) - 1);
        gos_CloseFile(f);
    }

    std::vector<std::string> found;
    for (char* n = gos_FindFiles("fio\\*.txt"); n; n = gos_FindFilesNext())
        found.push_back(n);
    gos_FindFilesClose();
    CHECK(found.size() == 2);
    CHECK(found.size() == 2 && found[0] == "B.TXT" && found[1] == "a.txt");

    found.clear();
    for (char* n = gos_FindDirectories("fio\\*.*"); n; n = gos_FindDirectoriesNext())
        found.push_back(n);
    gos_FindDirectoriesClose();
    CHECK(found.size() == 1 && found[0] == "sub");
    CHECK(gos_FindFiles("fio\\*.none") == NULL);
    gos_FindFilesClose();

    BYTE* data = NULL;
    SIZE_T size = 0;
    gos_GetFile("fio\\c.dat", &data, &size);
    CHECK(size == sizeof(text) - 1);
    CHECK(data && 0 == memcmp(data, text, size));
    gos_Free(data);
    CHECK(gos_FileSize("fio\\c.dat") == sizeof(text) - 1);

    CHECK(gos_RenameFile("fio\\c.dat", "fio\\d.dat"));
    CHECK(!gos_DoesFileExist("fio\\c.dat"));
    CHECK(gos_DeleteFile("fio\\d.dat"));
    CHECK(!gos_DeleteFile("fio\\d.dat"));
    CHECK(!gos_DeleteDirectory("fio\\sub"));   // not empty
    CHECK(gos_DeleteDirectory("fio\\sub\\deep"));
    CHECK(gos_DeleteDirectory("fio\\sub"));
}
