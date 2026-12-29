#include <vector>
#include "gos_env.h"
#include <map>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>

#include <SDL3/SDL_stdinc.h>

#include "gameos.hpp"
#include "gos_language.h"
#include "font3d.hpp"
#include "gos_font.h"

#ifdef LINUX_BUILD
#include <cstdarg>
#endif

#include "platform_stdlib.h"
#include "platform_str.h"

#include "render/render_device.h"
#include "render/shader_params.h"
#include "utils/Image.h"
#include "utils/vec.h"
#include "utils/string_utils.h"
#include "utils/timing.h"
#include "gos_render.h"
#include "gos_mods.h"

class gosRenderer;
class gosFont;

static const DWORD INVALID_TEXTURE_ID = 0;

static gosRenderer* g_gos_renderer = NULL;

void gos_FlushDrawBatch(); // defined after gosRenderer
gosRenderer* getGosRenderer() {
    return g_gos_renderer;
}

struct gosTextureInfo {
    int width_;
    int height_;
    gos_TextureFormat format_;
};

////////////////////////////////////////////////////////////////////////////////
class gosBuffer {
	friend class gosRenderer;
public:
	gos_render::BufferHandle buffer_;
	int element_size_;
	uint32_t count_;
	gosBUFFER_TYPE type_;
	gosBUFFER_USAGE usage_;
	// CPU copy of vertex / index data: gos_RenderShape merges shapes on the CPU
	std::vector<uint8_t> cpu_;
};

static gos_render::AttribType toAttribType(gosVERTEX_ATTRIB_TYPE type) {
	switch (type)
	{
	case gosVERTEX_ATTRIB_TYPE::BYTE: return gos_render::AttribType::Byte;
	case gosVERTEX_ATTRIB_TYPE::UNSIGNED_BYTE: return gos_render::AttribType::UByte;
	case gosVERTEX_ATTRIB_TYPE::SHORT: return gos_render::AttribType::Short;
	case gosVERTEX_ATTRIB_TYPE::UNSIGNED_SHORT: return gos_render::AttribType::UShort;
	case gosVERTEX_ATTRIB_TYPE::INT: return gos_render::AttribType::Int;
	case gosVERTEX_ATTRIB_TYPE::UNSIGNED_INT: return gos_render::AttribType::UInt;
	case gosVERTEX_ATTRIB_TYPE::FLOAT: return gos_render::AttribType::Float;
	default:
		gosASSERT(0 && "unknown vertex attrib type");
	}
	return gos_render::AttribType::Float;
}

////////////////////////////////////////////////////////////////////////////////
class gosVertexDeclaration {
	friend class gosRenderer;

	gosVERTEX_FORMAT_RECORD* vf_;
	uint32_t count_;

	gosVertexDeclaration() :vf_(0), count_(0) {}
public:

	static gosVertexDeclaration* create(gosVERTEX_FORMAT_RECORD* vf, int count)
	{
		gosVertexDeclaration* vdecl = new gosVertexDeclaration();
		if (!vdecl)
			return nullptr;

		vdecl->vf_ = new gosVERTEX_FORMAT_RECORD[count];
		memcpy(vdecl->vf_, vf, count * sizeof(gosVERTEX_FORMAT_RECORD));
		vdecl->count_ = count;
		vdecl->buildAttribs();

		return vdecl;
	}

	static void destroy(gosVertexDeclaration* vdecl)
	{
		delete[] vdecl->vf_;
		vdecl->count_ = -1;
		vdecl->vf_ = nullptr;
		delete vdecl;
	}

	// Attribute layout handed to the render device with each draw
	const gos_render::VertexAttrib* attribs() const { return attribs_.data(); }
	int numAttribs() const { return (int)attribs_.size(); }

private:
	void buildAttribs() {
		attribs_.resize(count_);
		for (uint32_t i = 0; i < count_; ++i) {
			const gosVERTEX_FORMAT_RECORD& rec = vf_[i];
			gos_render::VertexAttrib& a = attribs_[i];
			a.location = (int)rec.index;
			a.components = rec.num_components;
			a.type = toAttribType(rec.type);
			a.normalized = rec.normalized;
			a.stride = rec.stride;
			a.offset = rec.offset;
		}
	}

	std::vector<gos_render::VertexAttrib> attribs_;
};

class gosMaterialVariationHelper;
class gosMaterialVariation {
        friend class gosMaterialVariationHelper;
        char* defines_;
        char* unique_name_suffix_;

    public:
        gosMaterialVariation():defines_(nullptr), unique_name_suffix_(nullptr) {}
        const char* getDefinesString() const { return defines_; }
        const char* getUniqueSuffix() const { return unique_name_suffix_; }

        ~gosMaterialVariation()
        {
            delete[] defines_;
            delete[] unique_name_suffix_;
        }
};

class gosMaterialVariationHelper {
        std::vector<std::string> defines;
    public:

        void addDefine(const char* define)
        {
            defines.push_back(std::string(define));
        }

        void addDefines(const char** define)
        {
            gosASSERT(define);
            while(*define)
            {
                defines.push_back(std::string(*define));
                define++;
            }
        }

        void addDefines(const std::vector<std::string>& define)
        {
            defines.insert(defines.end(), define.begin(), define.end());
        }

        void getMaterialVariation(gosMaterialVariation& variation)
        {
            std::string defines_str = "#version 420\n";
            std::string unique_suffix_str = "#";
            for(auto d : defines)
            {
                defines_str.append("#define ");
                defines_str.append(d);
                defines_str.append(" = 1\n");

                unique_suffix_str.append(d);
                unique_suffix_str.append("#");
            }
            defines_str.append("\n");

            if(variation.defines_)
                delete[] variation.defines_;

            if(variation.unique_name_suffix_)
                delete[] variation.unique_name_suffix_;

            size_t size = defines_str.size() + 1;
            variation.defines_ = new char[size];
            memcpy(variation.defines_, defines_str.c_str(), size);
            variation.defines_[size-1]='\0';

            size = unique_suffix_str.size() + 1;
            variation.unique_name_suffix_ = new char[size];
            memcpy(variation.unique_name_suffix_, unique_suffix_str.c_str(), size);
            variation.unique_name_suffix_[size-1]='\0';
        }
};

enum class gosGLOBAL_SHADER_FLAGS : unsigned int
{
    ALPHA_TEST = 0
    // etc.
};

#define SHADER_FLAG_INDEX_TO_MASK(x) (1 << ((uint32_t)x))
#define SHADER_FLAG_MASK_TO_INDEX(x) (ffs(x)-1) // use __popcnt etc for windows, and move to platform_*.h

static const char* const g_shader_flags[] = {
    "ALPHA_TEST"
};


class gosRenderMaterial {

		static const std::string s_mvp;
		static const std::string s_fog_color;
    public:
        static gosRenderMaterial* load(const char* shader, const gosMaterialVariation& mvar) {
            gosASSERT(shader);
            gosRenderMaterial* pmat = new gosRenderMaterial();
            char vs[256];
            char ps[256];
            StringFormat(vs, 255, "shaders/%s.vert", shader);
            StringFormat(ps, 255, "shaders/%s.frag", shader);

            std::string sh_name = shader;
            sh_name.append(mvar.getUniqueSuffix());

            pmat->program_ = gos_render::device()->createShader(sh_name.c_str(), vs, ps, mvar.getDefinesString());
            if(!pmat->program_) {
                SPEW(("SHADERS", "Failed to create %s material\n", shader));
                delete pmat;
                return NULL;
            }
            
            pmat->name_ = new char[strlen(shader) + 1];
            strcpy(pmat->name_, shader);
            pmat->variant_name_ = sh_name;

            pmat->onLoad();

            return pmat;
        }


        void onLoad() {
            gosASSERT(program_);

            // gos_VERTEX: float x, y, z, rhw; DWORD argb; DWORD frgb; float u, v
            const int stride = sizeof(gos_VERTEX);
            const int pos = program_->attribLocation("pos");
            gosASSERT(pos >= 0);
            vertex_attribs_[0] = { pos, 4, gos_render::AttribType::Float, false, stride, 0 };
            vertex_attribs_[1] = { program_->attribLocation("color"), 4, gos_render::AttribType::UByte, true, stride, (int)(4*sizeof(float)) };
            vertex_attribs_[2] = { program_->attribLocation("fog"), 4, gos_render::AttribType::UByte, true, stride, (int)(4*sizeof(float) + sizeof(uint32_t)) };
            vertex_attribs_[3] = { program_->attribLocation("texcoord"), 2, gos_render::AttribType::Float, false, stride, (int)(4*sizeof(float) + 2*sizeof(uint32_t)) };
        }

        // gos_VERTEX layout for this shader's attribute locations
        const gos_render::VertexAttrib* vertexAttribs() const { return vertex_attribs_; }
        static const int NUM_VERTEX_ATTRIBS = 4;

        static void destroy(gosRenderMaterial* pmat) {
            gosASSERT(pmat);
            if(pmat->program_) {
                gos_render::device()->destroyShader(pmat->variant_name_.c_str());
                pmat->program_ = 0;
            }

            delete[] pmat->name_;
            pmat->name_ = 0;
            delete pmat;
        }

        void checkReload()
        {
            if(program_) {
                if(program_->needsReload()) {
                    if(program_->reload())
                        onLoad();
                }
            }
        }

        bool setSamplerUnit(const std::string& sampler_name, uint32_t unit) {
            gosASSERT(!sampler_name.empty());
            return program_->setSampler(sampler_name, (int)unit);
        }

        bool setUniformBlock(const std::string& uniform_block_name, uint32_t unit) {
            gosASSERT(!uniform_block_name.empty());
            return program_->setUniformBlock(uniform_block_name, (int)unit);
        }

        bool setTransform(const mat4& m) {
            program_->setMat4(s_mvp, m);
            return true;
        }

		bool setFogColor(const vec4& fog_color) {
            program_->setFloat4(s_fog_color, fog_color);
            return true;
		}

        void apply() {
            gosASSERT(program_);
            program_->apply();
        }

        const char* getName() const { return name_; }

        gos_render::Shader* getShader() { return program_; }

		void end() {
            gos_render::device()->endShader();
        }

    private:
        gosRenderMaterial():
            program_(NULL)
            , name_(NULL)
        {
        }

        gos_render::Shader* program_;
        char* name_;
        std::string variant_name_; // name the shader was created under
        gos_render::VertexAttrib vertex_attribs_[NUM_VERTEX_ATTRIBS];
};

const std::string gosRenderMaterial::s_mvp = std::string("mvp");
const std::string gosRenderMaterial::s_fog_color = std::string("fog_color");

class gosMesh {
    public:
        typedef WORD INDEX_TYPE;

        static gosMesh* makeMesh(gosPRIMITIVETYPE prim_type, int vertex_capacity, int index_capacity = 0) {
            using namespace gos_render;
            BufferHandle vb = device()->createBuffer(BufferKind::Vertex, BufferUsage::Dynamic, 0, sizeof(gos_VERTEX)*vertex_capacity);
            if(!vb)
                return NULL;

            BufferHandle ib = 0;
            if(index_capacity > 0) {
                ib = device()->createBuffer(BufferKind::Index, BufferUsage::Dynamic, 0, sizeof(INDEX_TYPE)*index_capacity);
                if(!ib)
                    return NULL;
            }

            gosMesh* mesh = new gosMesh(prim_type, vertex_capacity, index_capacity);
            mesh->vb_ = vb;
            mesh->ib_ = ib;
            mesh->pvertex_data_ = new gos_VERTEX[vertex_capacity];
            mesh->pindex_data_ = new INDEX_TYPE[index_capacity];
            return mesh;
        }

        static void destroy(gosMesh* pmesh) {

            gosASSERT(pmesh);

            delete[] pmesh->pvertex_data_;
            delete[] pmesh->pindex_data_;

            gos_render::device()->destroyBuffer(pmesh->vb_);
            gos_render::device()->destroyBuffer(pmesh->ib_);
            delete pmesh;
        }

        bool addVertices(gos_VERTEX* vertices, int count) {
            if(num_vertices_ + count <= vertex_capacity_) {
                memcpy(pvertex_data_ + num_vertices_, vertices, sizeof(gos_VERTEX)*count);
                num_vertices_ += count;
                return true;
            }
            return false;
        }

        bool addIndices(INDEX_TYPE* indices, int count) {
            if(num_indices_ + count <= index_capacity_) {
                memcpy(pindex_data_ + num_indices_, indices, sizeof(INDEX_TYPE)*count);
                num_indices_ += count;
                return true;
            }
            return false;
        }

        int getVertexCapacity() const { return vertex_capacity_; }
        int getIndexCapacity() const { return index_capacity_; }
        int getNumVertices() const { return num_vertices_; }
        int getNumIndices() const { return num_indices_; }
        const gos_VERTEX* getVertices() const { return pvertex_data_; }
        gos_VERTEX* getMutableVertices() { return pvertex_data_; }
        const WORD* getIndices() const { return pindex_data_; }

        int getIndexSizeBytes() const { return sizeof(INDEX_TYPE); }

        void rewind() { num_vertices_ = 0; num_indices_ = 0; }

        void draw(gosRenderMaterial* material) const;
        void drawIndexed(gosRenderMaterial* material) const;

		static void drawIndexed(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, gosRenderMaterial* material);
		static void drawIndexed(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl);

		static const std::string s_tex1;

    private:

        gosMesh(gosPRIMITIVETYPE prim_type, int vertex_capacity, int index_capacity)
            : vertex_capacity_(vertex_capacity)
            , index_capacity_(index_capacity)
            , num_vertices_(0)
            , num_indices_(0)
            , pvertex_data_(NULL)    
            , pindex_data_(NULL)    
            , prim_type_(prim_type)
            , vb_(0)
            , ib_(0)
         {
         }

        int vertex_capacity_;
        int index_capacity_;
        int num_vertices_;
        int num_indices_;
        gos_VERTEX* pvertex_data_;
        INDEX_TYPE* pindex_data_;
        gosPRIMITIVETYPE prim_type_;

        gos_render::BufferHandle vb_;
        gos_render::BufferHandle ib_;
};

static gos_render::Primitive toPrimitive(gosPRIMITIVETYPE pt) {
    switch(pt) {
        case PRIMITIVE_POINTLIST: return gos_render::Primitive::Points;
        case PRIMITIVE_LINELIST: return gos_render::Primitive::Lines;
        case PRIMITIVE_TRIANGLELIST: return gos_render::Primitive::Triangles;
        default: gosASSERT(0 && "Wrong primitive type");
    }
    return gos_render::Primitive::Triangles;
}

const std::string gosMesh::s_tex1 = std::string("tex1");

void gosMesh::draw(gosRenderMaterial* material) const
{
    gosASSERT(material);

    if(num_vertices_ == 0)
        return;

    using namespace gos_render;
    device()->updateBuffer(vb_, BufferKind::Vertex, pvertex_data_, num_vertices_*sizeof(gos_VERTEX));

    material->apply();
    material->setSamplerUnit(s_tex1, 0);

    device()->draw(toPrimitive(prim_type_), vb_, material->vertexAttribs(),
                   gosRenderMaterial::NUM_VERTEX_ATTRIBS, 0, num_vertices_);

    material->end();
}

void gosMesh::drawIndexed(gosRenderMaterial* material) const
{
    gosASSERT(material);

    if(num_vertices_ == 0)
        return;

    using namespace gos_render;
    device()->updateBuffer(vb_, BufferKind::Vertex, pvertex_data_, num_vertices_*sizeof(gos_VERTEX));
    device()->updateBuffer(ib_, BufferKind::Index, pindex_data_, num_indices_*sizeof(INDEX_TYPE));

    material->apply();
    material->setSamplerUnit(s_tex1, 0);

    device()->drawIndexed(toPrimitive(prim_type_), vb_, ib_, getIndexSizeBytes(), material->vertexAttribs(),
                          gosRenderMaterial::NUM_VERTEX_ATTRIBS, num_indices_);

    material->end();
}

void gosMesh::drawIndexed(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, gosRenderMaterial* material)
{
	gosASSERT(material);

	int index_size = ib->element_size_;
	gosASSERT(index_size == 2 || index_size == 4);

	if (ib->count_ == 0)
		return;

	material->apply();
	material->setSamplerUnit(s_tex1, 0);

	gos_render::device()->drawIndexed(gos_render::Primitive::Triangles, vb->buffer_, ib->buffer_, index_size,
	                                  vdecl->attribs(), vdecl->numAttribs(), ib->count_);

	material->end();
}

void gosMesh::drawIndexed(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl)
{
	int index_size = ib->element_size_;
	gosASSERT(index_size == 2 || index_size == 4);

	if (ib->count_ == 0)
		return;

	// uses the material the caller applied (gos_ApplyRenderMaterial)
	gos_render::device()->drawIndexed(gos_render::Primitive::Triangles, vb->buffer_, ib->buffer_, index_size,
	                                  vdecl->attribs(), vdecl->numAttribs(), ib->count_);

	gos_render::device()->endShader();
}



class gosTexture;
// Texture atlas for small square textures (defined after gosTexture)
void gos_AtlasAdd(gosTexture* t, const void* pixels, TexFormat fmt);
void gos_AtlasUpdate(gosTexture* t, const void* rgba);
void gos_AtlasRemove(gosTexture* t);

// -no-batching: every call is drawn on its own (as before batching)
static bool g_draw_batching = true;
void gos_SetDrawBatching(bool enable) { g_draw_batching = enable; }

// -gpu-shapes: see gos_GPUShapesEnabled in gameos.hpp
static bool g_gpu_shapes = false;
void gos_SetGPUShapes(bool enable) { g_gpu_shapes = enable; }
bool gos_GPUShapesEnabled() { return g_gpu_shapes; }

class gosTexture {
    public:
        gosTexture(gos_TextureFormat fmt, const char* fname, DWORD hints, BYTE* pdata, DWORD size, bool from_memory)
        {


            format_ = fmt;
            if(fname) {
                filename_ = new char[strlen(fname)+1];
                strcpy(filename_, fname);
            } else {
                filename_ = 0;
            }
            texname_ = NULL;

            hints_ = hints;

            plocked_area_ = NULL;

            size_ = 0;
            pcompdata_ = NULL;
            if(size) {
                size_ = size;
                pcompdata_ = new BYTE[size];
                memcpy(pcompdata_, pdata, size);
            }

            is_locked_ = false;
            is_from_memory_ = from_memory;
        }

        gosTexture(gos_TextureFormat fmt, DWORD hints, DWORD w, DWORD h, const char* texname)
        {

            format_ = fmt;
            if(texname) {
                texname_ = new char[strlen(texname)+1];
                strcpy(texname_, texname);
            } else {
                texname_ = 0;
            }
            filename_ = NULL;
            hints_ = hints;

            plocked_area_ = NULL;

            size_ = 0;
            pcompdata_ = NULL;
            tex_.w = w;
            tex_.h = h;

            is_locked_ = false;
            is_from_memory_ = true;
        }

        bool createHardwareTexture();

        ~gosTexture() {


            gosASSERT(is_locked_ == false);

            if(pcompdata_)
                delete[] pcompdata_;
            if(filename_)
                delete[] filename_;
            if(texname_)
                delete[] texname_;

            gos_AtlasRemove(this);
            gos_render::device()->destroyTexture(&tex_);
        }

        uint32_t getTextureId() const { return tex_.id; }
        const Texture& getTexture() const { return tex_; }

        // Lock/Unlock exchange BGRA pixels (D3D order); the backends store
        // RGBA. A CPU copy of the pixels (shadow_) means locking never waits
        // for the GPU: it is filled when the texture is created from memory,
        // or by a single readback the first time a file texture is locked,
        // and kept up to date by Unlock().
        BYTE* Lock(int mipl_level, bool is_read_only, int* pitch) {
            (void)mipl_level;
            gosASSERT(is_locked_ == false);
            is_locked_ = true;
            // TEXTUREPTR::Pitch is measured in DWORDs: tightly packed rows
            gosASSERT(pitch);
            *pitch = tex_.w;

            gosASSERT(!plocked_area_);
            lock_type_read_only_ = is_read_only;
            const size_t num_pixels = (size_t)tex_.w * tex_.h;
            if(shadow_.empty()) {
                shadow_.resize(num_pixels * 4);
                gos_render::device()->readTexture(tex_, shadow_.data(), TF_RGBA8);
                ++s_shadow_readbacks;
            }
            plocked_area_ = new BYTE[num_pixels * 4];
            const DWORD* src = (const DWORD*)shadow_.data();
            DWORD* dst = (DWORD*)plocked_area_;
            for(size_t i = 0; i < num_pixels; ++i)
                dst[i] = swapRedBlue(src[i]);
            return plocked_area_;
        }

        void Unlock() {
            gosASSERT(is_locked_ == true);

            if(!lock_type_read_only_) {
                const size_t num_pixels = (size_t)tex_.w * tex_.h;
                const DWORD* src = (const DWORD*)plocked_area_;
                DWORD* dst = (DWORD*)shadow_.data();
                for(size_t i = 0; i < num_pixels; ++i)
                    dst[i] = swapRedBlue(src[i]);
                gos_FlushDrawBatch(); // pending draws see the old pixels
                gos_render::device()->updateTexture(tex_, shadow_.data(), TF_RGBA8);
                if(atlas_page_ >= 0)
                    gos_AtlasUpdate(this, shadow_.data());
            }

            delete[] plocked_area_;
            plocked_area_ = NULL;

            is_locked_ = false;
        }

        // Replaces all pixels; rgba is in the backends' RGBA order
        void updateRGBA(const uint8_t* rgba) {
            gosASSERT(is_locked_ == false);
            const size_t bytes = (size_t)tex_.w * tex_.h * 4;
            shadow_.assign(rgba, rgba + bytes);
            gos_FlushDrawBatch(); // pending draws see the old pixels
            gos_render::device()->updateTexture(tex_, shadow_.data(), TF_RGBA8);
            if(atlas_page_ >= 0)
                gos_AtlasUpdate(this, shadow_.data());
        }

        // Number of textures that had to be read back from the GPU once
        static uint32_t s_shadow_readbacks;

        void getTextureInfo(gosTextureInfo* texinfo) const {
            gosASSERT(texinfo);
            texinfo->width_ = tex_.w;
            texinfo->height_ = tex_.h;
            texinfo->format_ = format_;
        }

    private:
        BYTE* pcompdata_;
        BYTE* plocked_area_;
        DWORD size_;
        Texture tex_;

        gos_TextureFormat format_;
        char* filename_;
        char* texname_;
        DWORD hints_;

        bool is_locked_;
        bool lock_type_read_only_;
        bool is_from_memory_; // not loaded from file
        std::vector<uint8_t> shadow_; // RGBA8 copy of the pixels, see Lock()
    public:
        // Copy in a shared atlas page (gos_AtlasAdd), -1 = none
        int atlas_page_ = -1;
        int atlas_slot_ = -1;

        // BGRA <-> RGBA (the same swap both ways)
        static DWORD swapRedBlue(DWORD c) {
            return (c & 0xFF00FF00) | ((c & 0xFF) << 16) | ((c >> 16) & 0xFF);
        }
};

uint32_t gosTexture::s_shadow_readbacks = 0;

// ------------------------------------------------------------------ atlas
// Small square textures (terrain tiles are 64x64) also get a copy in a
// shared 1024x1024 page, one page per tile size. A draw whose texture
// coordinates stay inside the tile (see gos_AtlasLookup) can then use the
// page instead, so consecutive draws with different tiles batch together.
// Sampling positions are unchanged: coordinates are remapped exactly and
// the tile's own texels are the only ones ever read.
struct gosAtlasPage {
    Texture tex;
    int tile;
    std::vector<int> free_slots;
};
static const int kAtlasPageSize = 1024;
static std::vector<gosAtlasPage> g_atlas_pages;

static void atlasSlotOrigin(const gosAtlasPage& page, int slot, int* x, int* y) {
    const int per_row = kAtlasPageSize / page.tile;
    *x = (slot % per_row) * page.tile;
    *y = (slot / per_row) * page.tile;
}

void gos_AtlasAdd(gosTexture* t, const void* pixels, TexFormat fmt) {
    const int s = t->getTexture().w;
    if(!g_draw_batching || !pixels || t->getTexture().h != s || (s != 32 && s != 64 && s != 128) ||
       (fmt != TF_RGB8 && fmt != TF_RGBA8))
        return;
    int page_index = -1;
    for(size_t i = 0; i < g_atlas_pages.size(); ++i)
        if(g_atlas_pages[i].tile == s && !g_atlas_pages[i].free_slots.empty())
            page_index = (int)i;
    if(page_index < 0) {
        gosAtlasPage page;
        page.tex = gos_render::device()->createTexture2D(kAtlasPageSize, kAtlasPageSize, TF_RGBA8, NULL);
        if(!page.tex.isValid())
            return;
        page.tile = s;
        const int slots = (kAtlasPageSize / s) * (kAtlasPageSize / s);
        for(int i = slots - 1; i >= 0; --i)
            page.free_slots.push_back(i);
        g_atlas_pages.push_back(page);
        page_index = (int)g_atlas_pages.size() - 1;
    }
    gosAtlasPage& page = g_atlas_pages[page_index];
    const int slot = page.free_slots.back();
    page.free_slots.pop_back();
    int x, y;
    atlasSlotOrigin(page, slot, &x, &y);
    gos_render::device()->updateTextureRegion(page.tex, x, y, s, s, pixels, fmt);
    t->atlas_page_ = page_index;
    t->atlas_slot_ = slot;
}

void gos_AtlasUpdate(gosTexture* t, const void* rgba) {
    if(t->atlas_page_ < 0)
        return;
    const gosAtlasPage& page = g_atlas_pages[t->atlas_page_];
    int x, y;
    atlasSlotOrigin(page, t->atlas_slot_, &x, &y);
    gos_render::device()->updateTextureRegion(page.tex, x, y, page.tile, page.tile, rgba, TF_RGBA8);
}

void gos_AtlasRemove(gosTexture* t) {
    if(t->atlas_page_ < 0 || t->atlas_page_ >= (int)g_atlas_pages.size())
        return;
    g_atlas_pages[t->atlas_page_].free_slots.push_back(t->atlas_slot_);
    t->atlas_page_ = t->atlas_slot_ = -1;
}

static void gos_AtlasShutdown() {
    for(gosAtlasPage& page : g_atlas_pages)
        gos_render::device()->destroyTexture(&page.tex);
    g_atlas_pages.clear();
}

// Where a draw with texture `t` and these vertices can sample the atlas
// instead: u' = x0 + u * scale (same for v). False if the texture is not in
// the atlas or a coordinate could read outside the tile.
struct gosAtlasHit {
    int page;
    float x0, y0, scale;
};
static bool gos_AtlasLookup(const gosTexture* t, bool linear, const gos_VERTEX* v, int n, gosAtlasHit* hit) {
    if(!t || t->atlas_page_ < 0 || n <= 0)
        return false;
    const gosAtlasPage& page = g_atlas_pages[t->atlas_page_];
    const float s = (float)page.tile;
    // nearest: texel floor(u * s) must be 0..s-1; linear: both texels of the
    // bilinear footprint, i.e. u * s within [0.5, s - 0.5]
    const float lo = linear ? 0.5f / s : 0.0f;
    const float hi = linear ? 1.0f - 0.5f / s : 1.0f;
    for(int i = 0; i < n; ++i) {
        if(!(v[i].u >= lo && v[i].v >= lo))
            return false;
        if(linear ? !(v[i].u <= hi && v[i].v <= hi) : !(v[i].u < hi && v[i].v < hi))
            return false;
    }
    int x, y;
    atlasSlotOrigin(page, t->atlas_slot_, &x, &y);
    hit->page = t->atlas_page_;
    hit->x0 = (float)x / kAtlasPageSize;
    hit->y0 = (float)y / kAtlasPageSize;
    hit->scale = s / kAtlasPageSize;
    return true;
}

struct gosTextAttribs {
    HGOSFONT3D FontHandle;
    DWORD Foreground;
    float Size;
    bool WordWrap;
    bool Proportional;
    bool Bold;
    bool Italic;
    DWORD WrapType;
    bool DisableEmbeddedCodes;
};

static void makeKindaSolid(Image& img) {
    // have to do this, otherwise texutre with zero alpha could be drawn with alpha blend enabled, evel though logically aplha blend should not be enabled!
    // (happens when drawing terrain, see TerrainQuad::draw() case when no detail and no owerlay bu t isCement is true)
    DWORD* pixels = (DWORD*)img.getPixels();
    for(int y=0;y<img.getHeight(); ++y) {
        for(int x=0;x<img.getWidth(); ++x) {
            DWORD pix = pixels[y*img.getWidth() + x];
            pixels[y*img.getWidth() + x] = pix | 0xff000000;
        }
    }
}

static bool doesLookLikeAlpha(const Image& img) {
    gosASSERT(img.getFormat() == FORMAT_RGBA8);

    DWORD* pixels = (DWORD*)img.getPixels();
    for(int y=0;y<img.getHeight(); ++y) {
        for(int x=0;x<img.getWidth(); ++x) {
            DWORD pix = pixels[y*img.getWidth() + x];
            if((0xFF000000 & pix) != 0xFF000000)
                return true;
        }
    }
    return false;
}

static gos_TextureFormat convertIfNecessary(Image& img, gos_TextureFormat gos_format) {

    const bool has_alpha_channel = FORMAT_RGBA8 == img.getFormat();

    if(gos_format == gos_Texture_Detect) {
        bool has_alpha = has_alpha_channel ? doesLookLikeAlpha(img) : false;
        gos_format = has_alpha ? gos_Texture_Alpha : gos_Texture_Solid;
    }

    if(gos_format == gos_Texture_Solid && has_alpha_channel)
        makeKindaSolid(img);

    return gos_format;
}

bool gosTexture::createHardwareTexture() {

    if(!is_from_memory_) {

        gosASSERT(filename_);

        Image img;
        if(!img.loadFromFile(gos_ModPathOr(filename_))) {
            SPEW(("DBG", "failed to load texture from file: %s\n", filename_));
            return false;
        }

        // check for only those formats, because lock.unlock may incorrectly work with different channes size (e.g. 16 or 32bit or floats)
        FORMAT img_fmt = img.getFormat();
        if(img_fmt != FORMAT_RGB8 && img_fmt != FORMAT_RGBA8) {
            STOP(("Unsupported texture format when loading %s\n", filename_));
        }

        TexFormat tf = img_fmt == FORMAT_RGB8 ? TF_RGB8 : TF_RGBA8;

        format_ = convertIfNecessary(img, format_);

        tex_ = gos_render::device()->createTexture2D(img.getWidth(), img.getHeight(), tf, img.getPixels());
        if(tex_.isValid())
            gos_AtlasAdd(this, img.getPixels(), tf);
        return tex_.isValid();

    } else if(pcompdata_ && size_ > 0) {

        // Texture supplied as an in-memory TGA image.
        Image img;
        if(!img.loadTGA(pcompdata_, size_)) {
            SPEW(("DBG", "failed to load texture from data, filename: %s, texname: %s\n", filename_? filename_ : "NO FILENAME", texname_?texname_:"NO TEXNAME"));
            return false;
        }

        FORMAT img_fmt = img.getFormat();

        if(img_fmt != FORMAT_RGB8 && img_fmt != FORMAT_RGBA8) {
            STOP(("Unsupported texture format when loading %s\n", filename_));
        }

        TexFormat tf = img_fmt == FORMAT_RGB8 ? TF_RGB8 : TF_RGBA8;

        format_ = convertIfNecessary(img, format_);

        tex_ = gos_render::device()->createTexture2D(img.getWidth(), img.getHeight(), tf, img.getPixels());
        if(tex_.isValid())
            gos_AtlasAdd(this, img.getPixels(), tf);
        return tex_.isValid();
    } else {
        gosASSERT(tex_.w >0 && tex_.h > 0);

        // No source data: create a magenta placeholder of the requested size.
        // Lock()/Unlock() always exchange RGBA8, so the storage format is
        // RGBA8 regardless of format_ (which only describes alpha usage).
        // The pixels are known here, so the CPU copy starts filled and
        // locking this texture never needs a GPU readback.
        TexFormat tf = TF_RGBA8;
        shadow_.resize((size_t)tex_.w * tex_.h * 4);
        DWORD* pdata = (DWORD*)shadow_.data();
        for(int i=0;i<tex_.w*tex_.h;++i)
            pdata[i] = 0xFF00FFFF;
        tex_ = gos_render::device()->createTexture2D(tex_.w, tex_.h, tf, shadow_.data());
        if(tex_.isValid())
            gos_AtlasAdd(this, shadow_.data(), tf);
        return tex_.isValid();
    }

}

////////////////////////////////////////////////////////////////////////////////
class gosFont {
        friend class gosRenderer;
    public:
        static gosFont* load(const char* fontFile);

        int getMaxCharWidth() const { return gi_.max_advance_; }
        int getMaxCharHeight() const { return gi_.font_line_skip_; }
        int getFontAscent() const { return gi_.font_ascent_; }

        int getCharWidth(int c) const;
        int getCharAdvance(int c) const;
        const gosGlyphMetrics& getGlyphMetrics(int c) const;


        DWORD getTextureId() const { return tex_id_; }
        // The twice-as-big copy a language pack can bring (<name>.x2), for
        // windows much bigger than 800x600; loaded the first time it is used
        const gosGlyphInfo* hiRes(DWORD* tex_id);
        const char* getName() const { return font_name_; }
        const char* getId() const { return font_id_; }

        uint32_t getRefCount() { return ref_count_; }
        uint32_t addRef() { return ++ref_count_; }
        uint32_t decRef() { gosASSERT(ref_count_>0); return --ref_count_; }

    private:
        static uint32_t destroy(gosFont* font);
        gosFont():font_name_(0), font_id_(0), tex_id_(0), ref_count_(1) {};
        ~gosFont();

        char* font_name_;
        char* font_id_;
        gosGlyphInfo gi_;
        DWORD tex_id_;
        uint32_t ref_count_;
        std::string hi_base_;          // where the .x2 copy would be, or empty
        bool hi_tried_ = false;
        gosGlyphInfo hi_gi_;
        DWORD hi_tex_id_ = 0;
};


////////////////////////////////////////////////////////////////////////////////
class gosRenderer {

    friend class gosShapeRenderer;

    typedef uint32_t RenderState[gos_MaxState];
	static const std::string s_Foreground;

    public:
        gosRenderer(graphics::RenderContextHandle ctx_h, graphics::RenderWindowHandle win_h, int w, int h) {
            width_ = w;
            height_ = h;
            ctx_h_ = ctx_h;
            win_h_ = win_h;
        }

        uint32_t addTexture(gosTexture* texture) {
            gosASSERT(texture);
            // Reuse slots freed by deleteTexture() so ids stay small and the
            // list does not grow with every texture loaded over a session.
            if(!freeTextureSlots_.empty()) {
                const uint32_t id = freeTextureSlots_.back();
                freeTextureSlots_.pop_back();
                gosASSERT(textureList_[id] == 0);
                textureList_[id] = texture;
                return id;
            }
            textureList_.push_back(texture);
            return (uint32_t)(textureList_.size()-1);
        }

        uint32_t addFont(gosFont* font) {
            gosASSERT(font);
            fontList_.push_back(font);
            return (uint32_t)(fontList_.size()-1);
        }

		uint32_t addBuffer(gosBuffer* buffer) {
			gosASSERT(buffer);
			bufferList_.push_back(buffer);
			return (uint32_t)(bufferList_.size() - 1);
		}

		uint32_t addVertexDeclaration(gosVertexDeclaration* vdecl) {
			gosASSERT(vdecl);
			vertexDeclarationList_.push_back(vdecl);
			return (uint32_t)(vertexDeclarationList_.size() - 1);
		}

        // Fonts are looked up by pointer/name, never by the index addFont()
        // returns, so erasing from the list is safe here.
        void deleteFont(gosFont* font) {
            
            struct equals_to {
                gosFont* fnt_;
                bool operator()(gosFont* fnt) {
                    return fnt == fnt_;
                }
            };

            equals_to eq;
            eq.fnt_ = font;

            std::vector<gosFont*>::iterator it = 
                std::find_if(fontList_.begin(), fontList_.end(), eq);
            if(it != fontList_.end())
            {
                gosFont* font = *it;
                if(0 == gosFont::destroy(font))
                    fontList_.erase(it);
            }
        }

		bool deleteBuffer(gosBuffer* buffer) {
			std::vector<gosBuffer*>::iterator it = std::find(bufferList_.begin(), bufferList_.end(), buffer);
			if (it != bufferList_.end())
			{
				bufferList_.erase(it);
				return true;
			}
			return false;
		}

		bool deleteVertexDeclaration(gosVertexDeclaration* vdecl) {
			std::vector<gosVertexDeclaration*>::iterator it = std::find(vertexDeclarationList_.begin(), vertexDeclarationList_.end(), vdecl);
			if (it != vertexDeclarationList_.end())
			{
				vertexDeclarationList_.erase(it);
				return true;
			}
			return false;
		}

        gosFont* findFont(const char* font_id) {
            
            struct equals_to {
                const char* font_id_;
                bool operator()(const gosFont* fnt) {
                    return strcmp(fnt->getId(), font_id_)==0;
                }
            };

            equals_to eq;
            eq.font_id_ = font_id;

            std::vector<gosFont*>::iterator it = 
                std::find_if(fontList_.begin(), fontList_.end(), eq);
            if(it != fontList_.end())
                return *it;
            return NULL;
        }

        gosTexture* getTexture(DWORD texture_id) {
            if(texture_id == INVALID_TEXTURE_ID) {
                gosASSERT(0 && "Should not be requested");
                return NULL;
            }
            gosASSERT(textureList_.size() > texture_id);
            gosASSERT(textureList_[texture_id] != 0);
            if(texture_id >= textureList_.size())
                return NULL;
            return textureList_[texture_id];
        }

        void deleteTexture(DWORD texture_id) {
            flushBatch(); // the pending batch may use it
            gosASSERT(textureList_.size() > texture_id);
            gosASSERT(textureList_[texture_id] != 0);
            delete textureList_[texture_id];
            textureList_[texture_id] = 0;
            freeTextureSlots_.push_back(texture_id);
        }

        uint32_t getFlagsFromStates()
        {
            return curStates_[gos_State_AlphaTest] ? SHADER_FLAG_INDEX_TO_MASK(gosGLOBAL_SHADER_FLAGS::ALPHA_TEST) : 0;
        }

        gosRenderMaterial* getRenderMaterial(const char* name) {

            uint32_t flags = getFlagsFromStates();
            return materialDB_[name][flags];
        }

        gosTextAttribs& getTextAttributes() { return curTextAttribs_; }
        void setTextPos(int x, int y) { curTextPosX_ = x; curTextPosY_ = y; }
        void getTextPos(int& x, int& y) { x = curTextPosX_; y = curTextPosY_; }
        void setTextRegion(int Left, int Top, int Right, int Bottom) {
            curTextLeft_ = Left;
            curTextTop_ = Top;
            curTextRight_ = Right;
            curTextBottom_ = Bottom;
        }

        int getTextRegionWidth() { return curTextRight_ - curTextLeft_; }
        int getTextRegionHeight() { return curTextBottom_ - curTextTop_; }

        void setupViewport(bool FillZ, float ZBuffer, bool FillBG, DWORD BGColor, float top, float left, float bottom, float right, bool ClearStencil = 0, DWORD StencilValue = 0) {

            clearDepth_ = FillZ;
            clearDepthValue_ = ZBuffer;
            clearColor_ = FillBG;
            clearColorValue_ = BGColor;
            clearStencil_ = ClearStencil;
            clearStencilValue_ = StencilValue;
            viewportTop_ = top;
            viewportLeft_ = left;
            viewportBottom_ = bottom;
            viewportRight_ = right;
        }

        void getViewportTransform(float* viewMulX, float* viewMulY, float* viewAddX, float* viewAddY) {
            gosASSERT(viewMulX && viewMulY && viewAddX && viewAddY);
            *viewMulX = (viewportRight_ - viewportLeft_)*width_;
            *viewMulY = (viewportBottom_ - viewportTop_)*height_;
            *viewAddX = viewportLeft_ * width_;
            *viewAddY = viewportTop_ * height_;
        }

		void setRenderViewport(const vec4& vp) { render_viewport_ = vp; }
		vec4 getRenderViewport() { return render_viewport_; }

		const mat4& getProj2Screen() { return projection_; }

        void setRenderState(gos_RenderState RenderState, int Value) {
            renderStates_[RenderState] = Value;
        }

        int getRenderState(gos_RenderState RenderState) const {
            return renderStates_[RenderState];
        }

        // Screen coordinates to clip space; the frame fills the window
        void updateProjection() {
            projection_ = mat4(2.0f / (float)width_, 0, 0.0f, -1.0f,
                    0, -2.0f / (float)height_, 0.0f, 1.0f,
                    0, 0, 1.0f, 0.0f,
                    0, 0, 0.0f, 1.0f);
        }

        // The window size hint changed: resize now, same resolution
        void refreshWindow() {
            reqWidth = width_;
            reqHeight = height_;
            pendingRequest = true;
        }

        void setScreenMode(DWORD width, DWORD height, DWORD bit_depth, bool GotoFullScreen, bool anti_alias) {
            reqWidth = width;
            reqHeight = height;
            reqBitDepth = bit_depth;
            reqAntiAlias = anti_alias;
            reqGotoFullscreen = GotoFullScreen;
            pendingRequest = true;
        }

        void pushRenderStates();
        void popRenderStates();

        void applyRenderStates();

        void drawQuads(gos_VERTEX* vertices, int count);
        void drawLines(gos_VERTEX* vertices, int count);
        void drawPoints(gos_VERTEX* vertices, int count);
        void drawTris(gos_VERTEX* vertices, int count);
        void drawIndexedTris(gos_VERTEX* vertices, int num_vertices, WORD* indices, int num_indices);
		void drawIndexedTris(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* mvp);
		void drawIndexedTris(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl);
        void drawText(const char* text);
        // gos_RenderShape: a lit, static mesh with its own transforms
        void drawShape(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* world,
                       const float* wvp, int light_index);

        void beginFrame();
        void endFrame();

        void init();
        void destroy();
        void flush();

        // Draw batching: consecutive gos_DrawTriangles / Quads / Lines /
        // Points / indexed triangle calls with identical render states are
        // merged into one draw. flushBatch() draws what is pending; it runs
        // when the state changes and before anything that could change
        // what the pending vertices look like (texture or buffer updates,
        // other kinds of draws, the end of the frame).
        void flushBatch();

        // debug interface
        void setNumDrawCallsToDraw(uint32_t num) { num_draw_calls_to_draw_ = num; }
        uint32_t getNumDrawCallsToDraw() { return num_draw_calls_to_draw_; }
        void setBreakOnDrawCall(bool b_break) { break_on_draw_call_ = b_break; }
        bool getBreakOnDrawCall() { return break_on_draw_call_; }
        void setBreakDrawCall(uint32_t num) { break_draw_call_num_ = num; }

        graphics::RenderContextHandle getRenderContextHandle() { return ctx_h_; }

        uint32_t getRenderState(gos_RenderState render_state) { return curStates_[render_state]; }

        gosRenderMaterial* selectBasicRenderMaterial(const RenderState& rs) const ;
        gosRenderMaterial* selectLightedRenderMaterial(const RenderState& rs) const ;

		void handleEvents();

    private:

        bool beforeDrawCall();
        void afterDrawCall();

        enum class BatchKind { None, Tris, Lines, Points, IndexedTris, Shapes };
        // gos_RenderShape batch: vertices transformed to world space, drawn
        // with the view-projection matrix shared by the shapes
        void drawShapeUnbatched(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* world,
                                const float* wvp, int light_index);
        void flushShapes();
        std::vector<uint8_t> shape_vertices_;
        std::vector<WORD> shape_indices_;
        HGOSVERTEXDECLARATION shape_vdecl_ = NULL;
        float shape_vp_[16];
        int shape_light_ = 0;
        vec4 shape_viewport_;
        gos_render::BufferHandle shape_vb_ = 0, shape_ib_ = 0;
        // Makes room for a draw of `kind` with the current render states:
        // flushes the pending batch unless the draw can be appended to it.
        // `v` (n vertices) are the vertices of the draw: when its texture is
        // in the atlas and the coordinates allow it, the draw uses the atlas
        // page and *remap is set to the coordinate transform to apply.
        gosMesh* beginBatch(BatchKind kind, int num_vertices, int num_indices,
                            const gos_VERTEX* v = NULL, int n = 0, const gosAtlasHit** remap = NULL);
        void mirrorCurStates();
        BatchKind batch_kind_ = BatchKind::None;
        uint32_t batch_states_[gos_MaxState]; // texture: handle or atlas page key
        uint32_t batch_texture_ = 0;          // texture handle of the first draw
        gosAtlasHit batch_atlas_;
        bool batch_uses_atlas_ = false;

        // render target size
        int width_;
        int height_;
        graphics::RenderContextHandle ctx_h_;
        graphics::RenderWindowHandle win_h_;

        // fits vertices into viewport
        mat4 projection_;

		vec4 fog_color_;

        void initRenderStates();

        std::vector<gosTexture*> textureList_;
        std::vector<uint32_t> freeTextureSlots_; // indices of null entries in textureList_
        std::vector<gosFont*> fontList_;
        std::vector<gosBuffer*> bufferList_;
        std::vector<gosVertexDeclaration*> vertexDeclarationList_;
        std::vector<gosRenderMaterial*> materialList_;
		typedef std::map<uint32_t, gosRenderMaterial*> MaterialDBValue_t;
		typedef std::map<std::string, MaterialDBValue_t> MaterialDB_t;
        MaterialDB_t materialDB_;

        DWORD reqWidth;
        DWORD reqHeight;
        DWORD reqBitDepth;
        DWORD reqAntiAlias;
        bool reqGotoFullscreen;
        bool pendingRequest;

        // states data
        RenderState curStates_;
        RenderState renderStates_;

        static const int RENDER_STATES_STACK_SIZE = 16;
        int renderStatesStackPointer;
        RenderState statesStack_[RENDER_STATES_STACK_SIZE];
        //

        // text data
        gosTextAttribs curTextAttribs_;

        int curTextPosX_;
        int curTextPosY_;

        int curTextLeft_;
        int curTextTop_;
        int curTextRight_;
        int curTextBottom_;
        //
        
        // viewport config
        bool clearDepth_;
        float clearDepthValue_;
        bool clearColor_;
        DWORD clearColorValue_;
        bool clearStencil_;
        DWORD clearStencilValue_;
        float viewportTop_;
        float viewportLeft_;
        float viewportBottom_;
        float viewportRight_;
        //

		vec4 render_viewport_;
        
        gosMesh* quads_;
        gosMesh* tris_;
        gosMesh* indexed_tris_;
        gosMesh* lines_;
        gosMesh* points_;
        gosMesh* text_;
        gosRenderMaterial* basic_material_;
        gosRenderMaterial* basic_tex_material_;
        gosRenderMaterial* text_material_;

        gosRenderMaterial* basic_lighted_material_;
        gosRenderMaterial* basic_tex_lighted_material_;
        //
        uint32_t num_draw_calls_;
        uint32_t num_draw_calls_to_draw_;
        bool break_on_draw_call_;
        uint32_t break_draw_call_num_;

};

const std::string gosRenderer::s_Foreground = std::string("Foreground");


void gosRenderer::init() {
    initRenderStates();

	graphics::get_drawable_size(win_h_, &Environment.drawableWidth, &Environment.drawableHeight);
    updateProjection();

    // setup viewport
    setupViewport(true, 1.0f, true, 0, 0.0f, 0.0f, 1.0f, 1.0f);

    quads_ = gosMesh::makeMesh(PRIMITIVE_TRIANGLELIST, 1024*10);
    gosASSERT(quads_);
    tris_ = gosMesh::makeMesh(PRIMITIVE_TRIANGLELIST, 1024*10);
    gosASSERT(tris_);
    indexed_tris_ = gosMesh::makeMesh(PRIMITIVE_TRIANGLELIST, 1024*10, 1024*10);
    gosASSERT(indexed_tris_);
    lines_ = gosMesh::makeMesh(PRIMITIVE_LINELIST, 1024*10);
    gosASSERT(lines_);
    points_= gosMesh::makeMesh(PRIMITIVE_POINTLIST, 1024*10);
    gosASSERT(points_);
    text_ = gosMesh::makeMesh(PRIMITIVE_TRIANGLELIST, 4024 * 6);
    gosASSERT(text_);


    const char* shader_list[] = {"gos_vertex", "gos_tex_vertex", "gos_text", "gos_vertex_lighted", "gos_tex_vertex_lighted"};
    gosRenderMaterial** shader_ptr_list[] = { &basic_material_, &basic_tex_material_, &text_material_, &basic_lighted_material_, &basic_tex_lighted_material_};

    static_assert(COUNTOF(shader_list) == COUNTOF(shader_ptr_list), "Arrays myst have same size");
    uint32_t combinations[] = {0, SHADER_FLAG_INDEX_TO_MASK(gosGLOBAL_SHADER_FLAGS::ALPHA_TEST)};

    for(size_t i=0; i<COUNTOF(combinations); ++i)
    {
        std::vector<std::string> defines;
        for(size_t bit = 0; bit < 32; ++bit)
        {
            uint32_t bit_mask = 1<<bit;
            if(bit_mask & combinations[i])
            {
                std::string s = g_shader_flags[bit];
                defines.push_back(s);
            }
        }

        gosMaterialVariationHelper helper;
        helper.addDefines(defines);
        gosMaterialVariation mvar;
        helper.getMaterialVariation(mvar);

        //TODO: remove texture / no texture variants and move it to flags
        
        for(uint32_t sh_idx = 0; sh_idx < COUNTOF(shader_list); ++sh_idx)
        {
            gosRenderMaterial* pmat = gosRenderMaterial::load(shader_list[sh_idx], mvar);
            gosASSERT(pmat);
            materialList_.push_back(pmat);
            materialDB_[ shader_list[sh_idx] ].insert(std::make_pair(combinations[i], pmat));

            *shader_ptr_list[sh_idx] = pmat;
        }
    }


    pendingRequest = false;

    num_draw_calls_ = 0;
    num_draw_calls_to_draw_ = 0;
    break_on_draw_call_ = false;
    break_draw_call_num_ = 0;

    // add fake texture so that no one will get 0 index, as it is invalid in this game
    DWORD tex_id = gos_NewEmptyTexture( gos_Texture_Solid, "DEBUG_this_is_not_a_real_texture_debug_it!", 1);
    (void)tex_id;
    gosASSERT(tex_id == INVALID_TEXTURE_ID);

	fog_color_ = vec4(1.0f, 1.0f, 1.0f, 1.0f);
}

void gosRenderer::destroy() {

    gos_render::device()->destroyBuffer(shape_vb_);
    gos_render::device()->destroyBuffer(shape_ib_);

    gosMesh::destroy(quads_);
    gosMesh::destroy(tris_);
    gosMesh::destroy(indexed_tris_);
    gosMesh::destroy(lines_);
    gosMesh::destroy(points_);
    gosMesh::destroy(text_);

    // (used to loop over fontList_.size(), leaking or overrunning materials)
    for(size_t i=0; i<materialList_.size(); i++) {
        gosRenderMaterial::destroy(materialList_[i]);
    }
    materialList_.clear();

    // delete fonts before textures, because they refer them
    for(size_t i=0; i<fontList_.size(); i++) {
        while(gosFont::destroy(fontList_[i])) {};
    }
    fontList_.clear();

    for(size_t i=0; i<textureList_.size(); i++) {
        delete textureList_[i];
    }
    textureList_.clear();
    freeTextureSlots_.clear();

    // after the textures: their destructors give their atlas slots back
    gos_AtlasShutdown();
}

void gosRenderer::initRenderStates() {

	renderStates_[gos_State_Texture] = INVALID_TEXTURE_ID;
	renderStates_[gos_State_Texture2] = INVALID_TEXTURE_ID;
    renderStates_[gos_State_Texture3] = INVALID_TEXTURE_ID;
	renderStates_[gos_State_Filter] = gos_FilterNone;
	renderStates_[gos_State_ZCompare] = 1; 
    renderStates_[gos_State_ZWrite] = 1;
	renderStates_[gos_State_AlphaTest] = 0;
	renderStates_[gos_State_Perspective] = 1;
	renderStates_[gos_State_Specular] = 0;
	renderStates_[gos_State_Dither] = 0;
	renderStates_[gos_State_Clipping] = 0;	
	renderStates_[gos_State_WireframeMode] = 0;
	renderStates_[gos_State_AlphaMode] = gos_Alpha_OneZero;
	renderStates_[gos_State_TextureAddress] = gos_TextureWrap;
	renderStates_[gos_State_ShadeMode] = gos_ShadeGouraud;
	renderStates_[gos_State_TextureMapBlend] = gos_BlendModulateAlpha;
	renderStates_[gos_State_MipMapBias] = 0;
	renderStates_[gos_State_Fog]= 0;
	renderStates_[gos_State_MonoEnable] = 0;
	renderStates_[gos_State_Culling] = gos_Cull_None;
	renderStates_[gos_State_StencilEnable] = 0;
	renderStates_[gos_State_StencilFunc] = gos_Cmp_Never;
	renderStates_[gos_State_StencilRef] = 0;
	renderStates_[gos_State_StencilMask] = 0xffffffff;
	renderStates_[gos_State_StencilZFail] = gos_Stencil_Keep;
	renderStates_[gos_State_StencilFail] = gos_Stencil_Keep;
	renderStates_[gos_State_StencilPass] = gos_Stencil_Keep;
	renderStates_[gos_State_Multitexture] = gos_Multitexture_None;
	renderStates_[gos_State_Ambient] = 0xffffff;
	renderStates_[gos_State_Lighting] = 0;
	renderStates_[gos_State_NormalizeNormals] = 0;
	renderStates_[gos_State_VertexBlend] = 0;

    applyRenderStates();
    renderStatesStackPointer = -1;
}

void gosRenderer::pushRenderStates()
{
    gosASSERT(renderStatesStackPointer>=-1 && renderStatesStackPointer < RENDER_STATES_STACK_SIZE - 1);
    if(!(renderStatesStackPointer>=-1 && renderStatesStackPointer < RENDER_STATES_STACK_SIZE - 1)) {
        return;
    }

    renderStatesStackPointer++;
    memcpy(&statesStack_[renderStatesStackPointer], &renderStates_, sizeof(renderStates_));
}

void gosRenderer::popRenderStates()
{
    gosASSERT(renderStatesStackPointer>=0 && renderStatesStackPointer < RENDER_STATES_STACK_SIZE);
    
    if(!(renderStatesStackPointer>=0 && renderStatesStackPointer < RENDER_STATES_STACK_SIZE)) {
        return;
    }

    memcpy(&renderStates_, &statesStack_[renderStatesStackPointer], sizeof(renderStates_));
    renderStatesStackPointer--;
}

void gosRenderer::applyRenderStates() {

    // Blending, depth, culling: one backend pipeline state
    bool valid = true;
    gos_render::device()->applyPipeline(gos_render::pipelineFromGosStates(renderStates_, &valid));
    gosASSERT(valid && "Unsupported culling / depth / alpha mode value");
    const gos_RenderState pipeline_states[] = { gos_State_Culling, gos_State_ZWrite,
        gos_State_ZCompare, gos_State_AlphaMode, gos_State_AlphaTest };
    for(size_t i = 0; i < COUNTOF(pipeline_states); ++i)
        curStates_[pipeline_states[i]] = renderStates_[pipeline_states[i]];

    fog_color_ = uint32_to_vec4(renderStates_[gos_State_Fog]);
    curStates_[gos_State_Fog] = renderStates_[gos_State_Fog];

    // Sampler state is bound with each texture (no mipmaps exist, so
    // trilinear filtering is bilinear)
    const gos_render::SamplerDesc sampler = gos_render::samplerFromGosStates(renderStates_);
    curStates_[gos_State_Filter] = renderStates_[gos_State_Filter];
    curStates_[gos_State_TextureAddress] = renderStates_[gos_State_TextureAddress];

    const uint32_t tex_states[] = { gos_State_Texture, gos_State_Texture2, gos_State_Texture3 };
    for(int i=0; i<(int)COUNTOF(tex_states); ++i) {
        DWORD gosTextureHandle = renderStates_[tex_states[i]];

        gosTexture* tex = gosTextureHandle == INVALID_TEXTURE_ID ? 0 : this->getTexture(gosTextureHandle);
        if(tex) {
            gos_render::device()->bindTexture(i, &tex->getTexture(), sampler);

            gosTextureInfo texinfo;
            tex->getTextureInfo(&texinfo);
            if(renderStates_[gos_State_TextureMapBlend] == gos_BlendDecal && texinfo.format_ == gos_Texture_Alpha)
            {
                PAUSE((""));
            }
        } else {
            gos_render::device()->bindTexture(i, NULL, sampler);
        }
        curStates_[tex_states[i]] = gosTextureHandle;
    }
}

void gosRenderer::beginFrame()
{
    gos_render::device()->beginFrame();
    num_draw_calls_ = 0;
}

// Shader hot reload is a development feature (-shader-reload): it stat()s
// every shader source twice a second.
static bool g_shader_hot_reload = false;
void gos_SetShaderHotReload(bool enable) { g_shader_hot_reload = enable; }

void gosRenderer::endFrame()
{
    flushBatch();
    if (!g_shader_hot_reload)
        return;
    // Check shader files for changes (hot reload) every half second.
    static uint64_t last_check_time = timing::get_wall_time_ms();
    const uint64_t now = timing::get_wall_time_ms();
    if(now - last_check_time > 500)
    {
        last_check_time = now; // previously never updated: stat()ed every frame
        for(size_t i=0; i< materialList_.size(); ++i)
        {
            materialList_[i]->checkReload();
        }
    }
}

void gos_UpdateProjection()
{
    if (g_gos_renderer)
        g_gos_renderer->updateProjection();
}

void __stdcall gos_SetWindowSizeHint(int width, int height)
{
    graphics::set_window_size_hint(width, height);
    if (g_gos_renderer)
        g_gos_renderer->refreshWindow();
}

// -windowed: ignore the game's fullscreen setting (tests, debugging)
static bool g_force_windowed = false;
void gos_SetForceWindowed(bool windowed) { g_force_windowed = windowed; }

void gosRenderer::handleEvents()
{
    if(pendingRequest) {
        flushBatch();

        width_ = reqWidth;
        height_ = reqHeight;

        if(graphics::resize_window(win_h_, width_, height_))
		{
            graphics::set_window_fullscreen(win_h_, reqGotoFullscreen && !g_force_windowed);

            Environment.screenWidth = width_;
            Environment.screenHeight = height_;

			graphics::get_drawable_size(win_h_, &Environment.drawableWidth, &Environment.drawableHeight);

        }
        updateProjection();
        pendingRequest = false;
    }
}

bool gosRenderer::beforeDrawCall()
{
    num_draw_calls_++;
    if(break_draw_call_num_ == num_draw_calls_ && break_on_draw_call_) {
        PAUSE(("Draw call %d break\n", num_draw_calls_ - 1));
    }

    return (num_draw_calls_ > num_draw_calls_to_draw_) && num_draw_calls_to_draw_ != 0;
}

void gosRenderer::afterDrawCall()
{
}

gosRenderMaterial* gosRenderer::selectBasicRenderMaterial(const RenderState& rs) const 
{
	const auto& sh_var = rs[gos_State_Texture]!=0 ?
		materialDB_.find("gos_tex_vertex")->second :
		materialDB_.find("gos_vertex")->second;
    uint32_t flags = rs[gos_State_AlphaTest] ? SHADER_FLAG_INDEX_TO_MASK(gosGLOBAL_SHADER_FLAGS::ALPHA_TEST) : 0;

    if(sh_var.count(flags))
        return sh_var.at(flags);
    else
    {
        STOP(("Trying to get variation which does not exist: shader: %s flags: %d\n", "basic", flags));
        return nullptr;
    }
}

gosRenderMaterial* gosRenderer::selectLightedRenderMaterial(const RenderState& rs) const
{
	const auto& sh_var = rs[gos_State_Texture]!=0 ?
		materialDB_.find("gos_tex_vertex_lighted")->second :
		materialDB_.find("gos_vertex_lighted")->second;
    uint32_t flags = rs[gos_State_AlphaTest] ? SHADER_FLAG_INDEX_TO_MASK(gosGLOBAL_SHADER_FLAGS::ALPHA_TEST) : 0;

    if(sh_var.count(flags))
        return sh_var.at(flags);
    else
    {
        STOP(("Trying to get variation which does not exist: shader: %s flags: %d\n", "lighted", flags));
        return nullptr;
    }
}

void gos_FlushDrawBatch() { if(g_gos_renderer) g_gos_renderer->flushBatch(); }

void gosRenderer::mirrorCurStates()
{
    // what applyRenderStates() records, without touching the device:
    // gos_GetRenderState reports the state of the last draw
    const gos_RenderState states[] = { gos_State_Culling, gos_State_ZWrite, gos_State_ZCompare,
        gos_State_AlphaMode, gos_State_AlphaTest, gos_State_Fog, gos_State_Filter,
        gos_State_TextureAddress, gos_State_Texture, gos_State_Texture2, gos_State_Texture3 };
    for(size_t i = 0; i < COUNTOF(states); ++i)
        curStates_[states[i]] = renderStates_[states[i]];
}

gosMesh* gosRenderer::beginBatch(BatchKind kind, int num_vertices, int num_indices,
                                 const gos_VERTEX* v, int n, const gosAtlasHit** remap)
{
    gosMesh* mesh = kind == BatchKind::Tris ? tris_ : kind == BatchKind::Lines ? lines_
                  : kind == BatchKind::Points ? points_ : indexed_tris_;

    // States the batch is keyed on: the texture becomes the atlas page when
    // the draw can sample it there
    uint32_t key[gos_MaxState];
    memcpy(key, renderStates_, sizeof(key));
    gosAtlasHit hit;
    bool atlas = false;
    if(g_draw_batching && remap && renderStates_[gos_State_Texture] != INVALID_TEXTURE_ID) {
        const bool linear = renderStates_[gos_State_Filter] != gos_FilterNone;
        atlas = gos_AtlasLookup(getTexture(renderStates_[gos_State_Texture]), linear, v, n, &hit);
        if(atlas)
            key[gos_State_Texture] = 0x40000000u | (uint32_t)hit.page;
    }
    if(remap)
        *remap = NULL;

    const bool same = batch_kind_ == kind && 0 == memcmp(batch_states_, key, sizeof(batch_states_));
    const bool fits = mesh->getNumVertices() + num_vertices <= mesh->getVertexCapacity() &&
                      mesh->getNumIndices() + num_indices <= mesh->getIndexCapacity() &&
                      // 16-bit indices are rebased by the vertex count
                      (kind != BatchKind::IndexedTris || mesh->getNumVertices() + num_vertices <= 0x10000);
    if(!same || !fits) {
        flushBatch();
        batch_kind_ = kind;
        memcpy(batch_states_, key, sizeof(batch_states_));
        batch_texture_ = renderStates_[gos_State_Texture];
        batch_uses_atlas_ = atlas;
    }
    if(atlas) {
        batch_atlas_ = hit; // x0 / y0 differ per tile: returned per draw
        *remap = &batch_atlas_;
    }
    mirrorCurStates();
    return mesh;
}

void gosRenderer::flushBatch()
{
    if(batch_kind_ == BatchKind::None)
        return;
    const BatchKind kind = batch_kind_;
    batch_kind_ = BatchKind::None;
    if(kind == BatchKind::Shapes) {
        flushShapes();
        return;
    }

    // draw with the states the batch was recorded with
    RenderState saved;
    memcpy(saved, renderStates_, sizeof(saved));
    memcpy(renderStates_, batch_states_, sizeof(renderStates_));
    renderStates_[gos_State_Texture] = batch_texture_;
    applyRenderStates();
    if(batch_uses_atlas_)
        gos_render::device()->bindTexture(0, &g_atlas_pages[batch_atlas_.page].tex,
                                          gos_render::samplerFromGosStates(renderStates_));

    gosRenderMaterial* mat = (kind == BatchKind::Tris || kind == BatchKind::IndexedTris)
        ? selectBasicRenderMaterial(curStates_) : basic_material_;
    gosASSERT(mat);
    mat->setTransform(projection_);
    mat->setFogColor(fog_color_);
    switch(kind) {
        case BatchKind::Tris: tris_->draw(mat); tris_->rewind(); break;
        case BatchKind::Lines: lines_->draw(mat); lines_->rewind(); break;
        case BatchKind::Points: points_->draw(mat); points_->rewind(); break;
        case BatchKind::IndexedTris: indexed_tris_->drawIndexed(mat); indexed_tris_->rewind(); break;
        default: break;
    }
    memcpy(renderStates_, saved, sizeof(renderStates_));
}

static void remapToAtlas(gos_VERTEX* v, int n, const gosAtlasHit* hit) {
    for(int i = 0; i < n; ++i) {
        v[i].u = hit->x0 + v[i].u * hit->scale;
        v[i].v = hit->y0 + v[i].v * hit->scale;
    }
}

void gosRenderer::drawQuads(gos_VERTEX* vertices, int count) {
    gosASSERT(vertices);

    if(beforeDrawCall()) return;

    // each quad becomes two triangles in the triangle batch
    const int num_quads = count / 4;
    const gosAtlasHit* remap;
    gosMesh* mesh = beginBatch(BatchKind::Tris, num_quads * 6, 0, vertices, count, &remap);
    gosASSERT(mesh->getNumVertices() + num_quads * 6 <= mesh->getVertexCapacity());
    const int first = mesh->getNumVertices();
    for(int i=0; i<count;i+=4) {
        mesh->addVertices(vertices + 4*i + 0, 1);
        mesh->addVertices(vertices + 4*i + 1, 1);
        mesh->addVertices(vertices + 4*i + 2, 1);

        mesh->addVertices(vertices + 4*i + 0, 1);
        mesh->addVertices(vertices + 4*i + 2, 1);
        mesh->addVertices(vertices + 4*i + 3, 1);
    }
    if(remap)
        remapToAtlas(mesh->getMutableVertices() + first, num_quads * 6, remap);
    if(!g_draw_batching)
        flushBatch();

    afterDrawCall();
}

void gosRenderer::drawLines(gos_VERTEX* vertices, int count) {
    gosASSERT(vertices);

    if(beforeDrawCall()) return;

    gosMesh* mesh = beginBatch(BatchKind::Lines, count, 0);
    gosASSERT(mesh->getNumVertices() + count <= mesh->getVertexCapacity());
    mesh->addVertices(vertices, count);
    if(!g_draw_batching)
        flushBatch();

    afterDrawCall();
}

void gosRenderer::drawPoints(gos_VERTEX* vertices, int count) {
    gosASSERT(vertices);

    if(beforeDrawCall()) return;

    gosMesh* mesh = beginBatch(BatchKind::Points, count, 0);
    gosASSERT(mesh->getNumVertices() + count <= mesh->getVertexCapacity());
    mesh->addVertices(vertices, count);
    if(!g_draw_batching)
        flushBatch();

    afterDrawCall();
}

void gosRenderer::drawTris(gos_VERTEX* vertices, int count) {
    gosASSERT(vertices);

    gosASSERT((count % 3) == 0);

    if(beforeDrawCall()) return;

    const gosAtlasHit* remap;
    gosMesh* mesh = beginBatch(BatchKind::Tris, count, 0, vertices, count, &remap);
    gosASSERT(mesh->getNumVertices() + count <= mesh->getVertexCapacity());
    const int first = mesh->getNumVertices();
    mesh->addVertices(vertices, count);
    if(remap)
        remapToAtlas(mesh->getMutableVertices() + first, count, remap);
    if(!g_draw_batching)
        flushBatch();

    afterDrawCall();
}

void gosRenderer::drawIndexedTris(gos_VERTEX* vertices, int num_vertices, WORD* indices, int num_indices) {
    gosASSERT(vertices && indices);

    gosASSERT((num_indices % 3) == 0);

    if(beforeDrawCall()) return;

    const gosAtlasHit* remap;
    gosMesh* mesh = beginBatch(BatchKind::IndexedTris, num_vertices, num_indices, vertices, num_vertices, &remap);
    gosASSERT(mesh->getNumVertices() + num_vertices <= mesh->getVertexCapacity());
    gosASSERT(mesh->getNumIndices() + num_indices <= mesh->getIndexCapacity());
    // indices refer to this call's vertices: rebase them
    const WORD base = (WORD)mesh->getNumVertices();
    mesh->addVertices(vertices, num_vertices);
    if(remap)
        remapToAtlas(mesh->getMutableVertices() + base, num_vertices, remap);
    if(base == 0) {
        mesh->addIndices(indices, num_indices);
    } else {
        WORD rebased[256];
        for(int i = 0; i < num_indices; i += 256) {
            const int n = num_indices - i < 256 ? num_indices - i : 256;
            for(int j = 0; j < n; ++j)
                rebased[j] = (WORD)(indices[i + j] + base);
            mesh->addIndices(rebased, n);
        }
    }
    if(!g_draw_batching)
        flushBatch();

    afterDrawCall();
}

// ------------------------------------------------------------- shapes
// Row-major 4x4 helpers (GameOS uploads matrices row major)
static void mat4Mul(const float* a, const float* b, float* out) {
    for(int r = 0; r < 4; ++r)
        for(int c = 0; c < 4; ++c)
            out[r*4+c] = a[r*4+0]*b[0*4+c] + a[r*4+1]*b[1*4+c] + a[r*4+2]*b[2*4+c] + a[r*4+3]*b[3*4+c];
}

static bool mat4Inverse(const float* m, float* out) {
    double inv[16];
    inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    const double det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if(det == 0.0)
        return false;
    for(int i = 0; i < 16; ++i)
        out[i] = (float)(inv[i] / det);
    return true;
}

// Every TG shape type creates its own declaration: compare the layouts
static bool sameLayout(HGOSVERTEXDECLARATION a, HGOSVERTEXDECLARATION b) {
    if(a == b)
        return true;
    if(!a || !b || a->numAttribs() != b->numAttribs())
        return false;
    for(int i = 0; i < a->numAttribs(); ++i) {
        const gos_render::VertexAttrib& x = a->attribs()[i];
        const gos_render::VertexAttrib& y = b->attribs()[i];
        if(x.location != y.location || x.components != y.components || x.type != y.type ||
           x.normalized != y.normalized || x.stride != y.stride || x.offset != y.offset)
            return false;
    }
    return true;
}

// Offsets of the float3 position (location 0) and normal (location 1) in a
// vertex declaration, or false if it has another layout
static bool shapeLayout(HGOSVERTEXDECLARATION vdecl, int* pos_offset, int* normal_offset, int* stride) {
    *pos_offset = *normal_offset = -1;
    const gos_render::VertexAttrib* a = vdecl->attribs();
    for(int i = 0; i < vdecl->numAttribs(); ++i) {
        const bool float3 = a[i].type == gos_render::AttribType::Float && a[i].components == 3;
        if(a[i].location == 0 && float3)
            *pos_offset = a[i].offset;
        if(a[i].location == 1 && float3)
            *normal_offset = a[i].offset;
        *stride = a[i].stride;
    }
    return *pos_offset >= 0 && *normal_offset >= 0;
}

// The buffer bound to LIGHT_DATA_ATTACHMENT_SLOT and how many bytes it holds
static gosBuffer* g_light_buffer = nullptr;
static size_t g_light_bytes = 0;

// Selects entry `light_index` of the LightsData buffer for the next draw
static void bindObjectLights(int light_index)
{
    if (!g_light_buffer || light_index < 0)
        return;
    const size_t offset = (size_t)light_index * gos_render::kObjectLightsSize;
    if (offset + gos_render::kObjectLightsSize > g_light_bytes)
        return;
    gos_render::device()->bindUniformBufferRange(LIGHT_DATA_ATTACHMENT_SLOT, g_light_buffer->buffer_, offset,
                                                 gos_render::kObjectLightsSize);
}

void gosRenderer::drawShapeUnbatched(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* world,
                                     const float* wvp, int light_index)
{
    applyRenderStates();
    gosRenderMaterial* mat = getRenderMaterial(renderStates_[gos_State_Texture] == 0 ? "gos_vertex_lighted" : "gos_tex_vertex_lighted");
    gosASSERT(mat);
    mat->getShader()->setMat4("world_", world);
    mat->getShader()->setMat4("wvp_", wvp);
    const float ld[4] = { (float)light_index, 0.0f, 0.0f, 0.0f };
    mat->getShader()->setFloat4("light_offset_", ld);
    mat->setUniformBlock("LightsData", LIGHT_DATA_ATTACHMENT_SLOT);
    bindObjectLights((int)ld[0]);
    mat->setUniformBlock("SceneData", SCENE_DATA_ATTACHMENT_SLOT);
    gos_ApplyRenderMaterial(mat);
    gosMesh::drawIndexed(ib, vb, vdecl);
}

void gosRenderer::drawShape(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* world,
                            const float* wvp, int light_index)
{
    gosASSERT(ib && vb && vdecl && world && wvp);
    if(beforeDrawCall()) return;

    int pos_offset, normal_offset, stride = 0;
    float inv_world[16], vp[16];
    const bool mergeable = g_draw_batching && ib->element_size_ == 2 && !vb->cpu_.empty() && !ib->cpu_.empty() &&
                           shapeLayout(vdecl, &pos_offset, &normal_offset, &stride) && stride > 0 &&
                           mat4Inverse(world, inv_world);
    if(!mergeable) {
        flushBatch();
        drawShapeUnbatched(ib, vb, vdecl, world, wvp, light_index);
        afterDrawCall();
        return;
    }
    // the camera part of the transform, shared by every shape of a frame
    mat4Mul(wvp, inv_world, vp);

    const int num_vertices = (int)(vb->cpu_.size() / stride);
    bool same = batch_kind_ == BatchKind::Shapes && sameLayout(shape_vdecl_, vdecl) && shape_light_ == light_index &&
                0 == memcmp(batch_states_, renderStates_, sizeof(batch_states_)) &&
                0 == memcmp(&shape_viewport_, &render_viewport_, sizeof(vec4)) &&
                shape_vertices_.size() / stride + num_vertices <= 0x10000;
    for(int i = 0; same && i < 16; ++i)
        same = fabsf(vp[i] - shape_vp_[i]) <= 1e-5f * (1.0f + fabsf(shape_vp_[i]));
    if(!same) {
        flushBatch();
        batch_kind_ = BatchKind::Shapes;
        memcpy(batch_states_, renderStates_, sizeof(batch_states_));
        batch_texture_ = renderStates_[gos_State_Texture];
        batch_uses_atlas_ = false;
        shape_vdecl_ = vdecl;
        shape_light_ = light_index;
        shape_viewport_ = render_viewport_;
        memcpy(shape_vp_, vp, sizeof(vp));
    }
    mirrorCurStates();

    // vertices in world space: position (w = 1) and normal (w = 0)
    const WORD base = (WORD)(shape_vertices_.size() / stride);
    const size_t first = shape_vertices_.size();
    shape_vertices_.insert(shape_vertices_.end(), vb->cpu_.begin(), vb->cpu_.begin() + (size_t)num_vertices * stride);
    for(int v = 0; v < num_vertices; ++v) {
        uint8_t* vert = shape_vertices_.data() + first + (size_t)v * stride;
        float p[3], n[3];
        memcpy(p, vert + pos_offset, sizeof(p));
        memcpy(n, vert + normal_offset, sizeof(n));
        float wp[3], wn[3];
        for(int r = 0; r < 3; ++r) {
            wp[r] = world[r*4+0]*p[0] + world[r*4+1]*p[1] + world[r*4+2]*p[2] + world[r*4+3];
            wn[r] = world[r*4+0]*n[0] + world[r*4+1]*n[1] + world[r*4+2]*n[2];
        }
        memcpy(vert + pos_offset, wp, sizeof(wp));
        memcpy(vert + normal_offset, wn, sizeof(wn));
    }
    const WORD* idx = (const WORD*)ib->cpu_.data();
    const uint32_t count = ib->count_;
    for(uint32_t i = 0; i < count; ++i)
        shape_indices_.push_back((WORD)(idx[i] + base));

    afterDrawCall();
}

void gosRenderer::flushShapes()
{
    RenderState saved;
    memcpy(saved, renderStates_, sizeof(saved));
    memcpy(renderStates_, batch_states_, sizeof(renderStates_));
    const vec4 saved_viewport = render_viewport_;
    render_viewport_ = shape_viewport_;

    if(!shape_vb_)
        shape_vb_ = gos_render::device()->createBuffer(gos_render::BufferKind::Vertex, gos_render::BufferUsage::Dynamic, NULL, 0);
    if(!shape_ib_)
        shape_ib_ = gos_render::device()->createBuffer(gos_render::BufferKind::Index, gos_render::BufferUsage::Dynamic, NULL, 0);
    gos_render::device()->updateBuffer(shape_vb_, gos_render::BufferKind::Vertex, shape_vertices_.data(), shape_vertices_.size());
    gos_render::device()->updateBuffer(shape_ib_, gos_render::BufferKind::Index, shape_indices_.data(),
                                       shape_indices_.size() * sizeof(WORD));

    applyRenderStates();
    gosRenderMaterial* mat = getRenderMaterial(batch_texture_ == 0 ? "gos_vertex_lighted" : "gos_tex_vertex_lighted");
    gosASSERT(mat);
    static const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    mat->getShader()->setMat4("world_", identity);
    mat->getShader()->setMat4("wvp_", shape_vp_);
    const float ld[4] = { (float)shape_light_, 0.0f, 0.0f, 0.0f };
    mat->getShader()->setFloat4("light_offset_", ld);
    mat->setUniformBlock("LightsData", LIGHT_DATA_ATTACHMENT_SLOT);
    bindObjectLights((int)ld[0]);
    mat->setUniformBlock("SceneData", SCENE_DATA_ATTACHMENT_SLOT);
    gos_ApplyRenderMaterial(mat);
    gos_render::device()->drawIndexed(gos_render::Primitive::Triangles, shape_vb_, shape_ib_, 2,
                                      shape_vdecl_->attribs(), shape_vdecl_->numAttribs(), (int)shape_indices_.size());
    gos_render::device()->endShader();

    shape_vertices_.clear();
    shape_indices_.clear();
    render_viewport_ = saved_viewport;
    memcpy(renderStates_, saved, sizeof(renderStates_));
}

void gosRenderer::drawIndexedTris(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* mvp)
{
    flushBatch();
    gosASSERT(ib && vb && mvp);
    gosASSERT((ib->count_ % 3) == 0);

    if(beforeDrawCall()) return;

    applyRenderStates();

    gosRenderMaterial* mat = selectLightedRenderMaterial(curStates_);
    gosASSERT(mat);

	mat4 transform(	mvp[0], mvp[1], mvp[2], mvp[3], 
					mvp[4], mvp[5], mvp[6], mvp[7],
					mvp[8], mvp[9], mvp[10], mvp[11],
					mvp[12], mvp[13], mvp[14], mvp[15]);

	vec4 vp = g_gos_renderer->getRenderViewport();

	mat->getShader()->setFloat4("vp", vp);
	mat->getShader()->setMat4("projection_", projection_);

    mat->setTransform(transform);

	gosMesh::drawIndexed(ib, vb, vdecl, mat);

    afterDrawCall();
}

void gosRenderer::drawIndexedTris(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl)
{
    flushBatch();
    gosASSERT(ib && vb);
    gosASSERT((ib->count_ % 3) == 0);

    if(beforeDrawCall()) return;

    applyRenderStates();

	// maybe getCurMaterial->set.... to not set it from outer code?
	//vec4 vp = g_gos_renderer->getRenderViewport();

	gosMesh::drawIndexed(ib, vb, vdecl);

    afterDrawCall();
}

static int nextTextCodepoint(const char*& text, size_t& remaining)
{
    const char* start = text;
    const Uint32 codepoint = SDL_StepUTF8(&text, &remaining);
    // Original resources can still contain standalone extended ASCII bytes.
    if (codepoint == SDL_INVALID_UNICODE_CODEPOINT && text == start + 1)
        return static_cast<unsigned char>(*start);
    return static_cast<int>(codepoint);
}

static bool isCjk(int codepoint)
{
    return (codepoint >= 0x3000 && codepoint <= 0x30ff) ||
           (codepoint >= 0x3100 && codepoint <= 0x312f) ||
           (codepoint >= 0x31a0 && codepoint <= 0x31bf) ||
           (codepoint >= 0x3400 && codepoint <= 0x9fff) ||
           (codepoint >= 0xf900 && codepoint <= 0xfaff) ||
           (codepoint >= 0xff01 && codepoint <= 0xff60) ||
           (codepoint >= 0x20000 && codepoint <= 0x323af);
}

static bool canBreakBetween(int left, int right)
{
    if (!isCjk(left) && !isCjk(right))
        return false;

    switch (left) {
        case 0x3008: case 0x300a: case 0x300c: case 0x300e: case 0x3010:
        case 0xff08: case '(': case '[':
            return false;
    }
    switch (right) {
        case 0x3001: case 0x3002: case 0x3009: case 0x300b: case 0x300d:
        case 0x300f: case 0x3011: case 0xff01: case 0xff09: case 0xff0c:
        case 0xff1a: case 0xff1b: case 0xff1f:
        case ')': case ']': case ',': case '.': case '!': case '?': case ':': case ';':
            return false;
    }
    return true;
}

static int findTextBreak(const char* text, int count, const gosFont* font,
                         int regionWidth, int* outWidth)
{
    const char* cursor = text;
    size_t remaining = count;
    int width = 0;

    while (remaining) {
        const char* segmentEnd = cursor;
        size_t segmentRemaining = remaining;
        int segmentWidth = 0;
        int previous = 0;
        while (segmentRemaining) {
            const char* next = segmentEnd;
            size_t nextRemaining = segmentRemaining;
            const int codepoint = nextTextCodepoint(next, nextRemaining);
            if (codepoint == ' ' || codepoint == '\n' ||
                (previous && canBreakBetween(previous, codepoint)))
                break;

            segmentWidth += font->getCharAdvance(codepoint);
            segmentEnd = next;
            segmentRemaining = nextRemaining;
            previous = codepoint;
        }

        // Keep the legacy rule for words that fill or exceed the remaining width.
        if (width + segmentWidth >= regionWidth && segmentEnd != cursor) {
            if (cursor == text) {
                width = segmentWidth;
                cursor = segmentEnd;
            }
            break;
        }

        width += segmentWidth;
        cursor = segmentEnd;
        remaining = segmentRemaining;
        if (remaining && *cursor == '\n') {
            ++cursor;
            break;
        }
        if (remaining && *cursor == ' ') {
            width += font->getCharAdvance(' ');
            ++cursor;
            --remaining;
        }
    }

    if (outWidth)
        *outWidth = width;
    return static_cast<int>(cursor - text);
}
// returnes num lines in text which should be wrapped in region_width
int calcTextHeight(const char* text, const int count, const gosFont* font, int region_width)
{
    int pos = 0;
    int num_lines = 0;
    while(pos < count) {

        int num_chars = findTextBreak(text + pos, count - pos, font, region_width, NULL);
        pos += num_chars;
        num_lines++;
    }
    return num_lines;
}

void addCharacter(gosMesh* text_, const float u, const float v, const float u2, const float v2, const float x, const float y, const float x2, const float y2) {

    gos_VERTEX tr, tl, br, bl;

    tl.x = x;
    tl.y = y;
    tl.z = 0;
    tl.u = u;
    tl.v = v;
    tl.argb = 0xffffffff;
    tl.frgb = 0xff000000;

    tr.x = x2;
    tr.y = y;
    tr.z = 0;
    tr.u = u2;
    tr.v = v;
    tr.argb = 0xffffffff;
    tr.frgb = 0xff000000;

    bl.x = x;
    bl.y = y2;
    bl.z = 0;
    bl.u = u;
    bl.v = v2;
    bl.argb = 0xffffffff;
    bl.frgb = 0xff000000;

    br.x = x2;
    br.y = y2;
    br.z = 0;
    br.u = u2;
    br.v = v2;
    br.argb = 0xffffffff;
    br.frgb = 0xff000000;

    text_->addVertices(&tl, 1);
    text_->addVertices(&tr, 1);
    text_->addVertices(&bl, 1);

    text_->addVertices(&tr, 1);
    text_->addVertices(&br, 1);
    text_->addVertices(&bl, 1);

}

// Translated test runs (MC2_L10N_MARK=1): reports translated text that does
// not fit the region it is drawn in, once per text: a line wider than the
// region (a word that cannot wrap), or more wrapped lines than the region
// has room for (at least one always fits). Drawn text is not clipped, so it
// runs over whatever is next to it. English text keeps the original layout
// and is left alone; so is untranslated text, which the test runs mark with
// \u300c...\u300d.
static void reportTextOverflow(const char* text, int count, const gosFont* font,
                               int regionWidth, int regionHeight)
{
    static const bool on = [] {
        const char* v = gos_Env(GosEnv::L10N_MARK);
        return v && *v && strcmp(v, "0") != 0;
    }();
    if (!on || regionWidth <= 0 || !font)
        return;
    bool translated = false;
    for (const char* c = text; *c && !translated; ++c) {
        if ((unsigned char)*c < 0x80)
            continue;
        if (!strncmp(c, "\xe3\x80\x8c", 3) || !strncmp(c, "\xe3\x80\x8d", 3))
            c += 2; // a mark
        else
            translated = true;
    }
    if (!translated)
        return;
    int widest = 0, lines = 0;
    for (int pos = 0; pos < count; ++lines) {
        int width = 0;
        const int n = findTextBreak(text + pos, count - pos, font, regionWidth, &width);
        if (n <= 0)
            break;
        if (text[pos + n - 1] == ' ')
            width -= font->getCharAdvance(' '); // the space the line ends on
        widest = std::max(widest, width);
        pos += n;
    }
    const int lineHeight = std::max(1, (int)font->getMaxCharHeight());
    const int room = std::max(1, (regionHeight + lineHeight / 2) / lineHeight);
    if (widest <= regionWidth && lines <= room)
        return;
    static std::vector<std::string> seen;
    if (std::find(seen.begin(), seen.end(), text) != seen.end())
        return;
    seen.push_back(text);
    fprintf(stderr, "[l10n] text overflow: \"%s\" needs %dx%d, region %dx%d\n", text, widest,
            lines * lineHeight, regionWidth, regionHeight);
}

void gosRenderer::drawText(const char* text) {
    flushBatch();
    gosASSERT(text);

    reportTextOverflow(text, (int)strlen(text), g_gos_renderer->getTextAttributes().FontHandle,
                       getTextRegionWidth(), getTextRegionHeight());

    if(beforeDrawCall()) return;

    const int count = (int)strlen(text);  
/*
    if(text_->getNumVertices() + count > text_->getCapacity()) {
        applyRenderStates();
        gosRenderMaterial* mat = 
            curStates_[gos_State_Texture]!=0 ? basic_tex_material_ : basic_material_;
        text_->draw(mat);
        text_->rewind();
    } 
*/

    gosASSERT(text_->getNumVertices() + 6 * count <= text_->getVertexCapacity());

    int ix, iy;
    getTextPos(ix, iy);
	float x = (float)ix, y = (float)iy;
    const float start_x = x;

    const gosTextAttribs& ta = g_gos_renderer->getTextAttributes();
    gosFont* font = ta.FontHandle;

    // A window 1.5 times 800x600 or more draws with the font's twice-as-big
    // copy, if it has one: same layout (advances and line height of the
    // normal font), only finer glyphs.
    DWORD tex_id = font->getTextureId();
    const gosGlyphInfo* hi = nullptr;
    if (Environment.drawableHeight * 2 >= height_ * 3) {
        DWORD hi_tex = 0;
        if ((hi = font->hiRes(&hi_tex)) != nullptr)
            tex_id = hi_tex;
    }
    const gosTexture* tex = getTexture(tex_id);
    gosTextureInfo ti;
    tex->getTextureInfo(&ti);
    const float oo_tex_width = 1.0f / (float)ti.width_;
    const float oo_tex_height = 1.0f / (float)ti.height_;
    
    const int font_height = font->getMaxCharHeight();
    const int font_ascent = font->getFontAscent();

    const int region_width = getTextRegionWidth();
    const int region_height = getTextRegionHeight();

    const int num_lines = calcTextHeight(text, count, font, region_width);
    if(ta.WrapType == 3) { // center in Y direction as well
        y += (region_height - num_lines * font_height) / 2;
    }
   
    int pos = 0;
    int str_width = 0;
    while(pos < count) {

        x = start_x;    
        int num_chars = findTextBreak(text + pos, count - pos, font, region_width, &str_width);

        // WrapType		- 0=Left aligned, 1=Right aligned, 2=Centered, 3=Centered in region (X and Y)
        switch(ta.WrapType) {
            case 0: break;
            case 1: x += region_width - str_width; break;
            case 2: x += (region_width - str_width) / 2; break;
            case 3: // see vertical centering above
                    x += (region_width - str_width) / 2;
                    break;
        }

        const char* line = text + pos;
        size_t lineBytes = num_chars;
        while (lineBytes) {
            const int c = nextTextCodepoint(line, lineBytes);

            const gosGlyphMetrics* hgm = hi ? hi->find(c) : nullptr;
            const gosGlyphMetrics& gm = hgm ? *hgm : font->getGlyphMetrics(c);
            const int ascent = hgm ? (int)hi->font_ascent_ : font_ascent;
            int char_off_x = gm.minx;
            int char_off_y = ascent - gm.maxy;
            int char_w = gm.maxx - gm.minx;
            int char_h = gm.maxy - gm.miny;

            uint32_t iu0 = gm.u + char_off_x;
            uint32_t iv0 = gm.v + char_off_y;
            uint32_t iu1 = iu0 + char_w;
            uint32_t iv1 = iv0 + char_h;

            float u0 = (float)iu0 * oo_tex_width;
            float v0 = (float)iv0 * oo_tex_height;
            float u1 = (float)iu1 * oo_tex_width;
            float v1 = (float)iv1 * oo_tex_height;

            const float k = hgm ? 0.5f : 1.0f; // twice-as-big glyphs in half-size boxes
            addCharacter(text_, u0, v0, u1, v1, x + k * char_off_x, y + k * char_off_y,
                         x + k * (char_off_x + char_w), y + k * (char_off_y + char_h));

            x += font->getCharAdvance(c);
        }
        y += font_height;
        pos += num_chars;
    }
    // Client code sets every other state; only texture and filter are changed
    // here, and both are restored after the draw so the caller never sees it.
    const int prev_texture = getRenderState(gos_State_Texture);
    const int prev_filter = getRenderState(gos_State_Filter);
    
    // All states are set by client code
    // so we only set font texture
    setRenderState(gos_State_Texture, tex_id);
    // the big copy is drawn smaller than its pixels (unless the window is
    // exactly twice 800x600): filter it
    setRenderState(gos_State_Filter, hi ? gos_FilterBiLinear : gos_FilterNone);

    // for now draw anyway because no render state saved for draw calls
    applyRenderStates();
    gosRenderMaterial* mat = text_material_;

    //ta.Foreground
    vec4 fg;
    fg.x = (float)((ta.Foreground & 0xFF0000) >> 16);
    fg.y = (float)((ta.Foreground & 0xFF00) >> 8);
    fg.z = (float)(ta.Foreground & 0xFF);
    fg.w = 255.0f;//(ta.Foreground & 0xFF000000) >> 24;
    fg = fg / 255.0f;
    mat->getShader()->setFloat4(s_Foreground, fg);
    //ta.Size 
    //ta.WordWrap 
    //ta.Proportional
    //ta.Bold
    //ta.Italic
    //ta.WrapType
    //ta.DisableEmbeddedCodes

    mat->setTransform(projection_);
    mat->setFogColor(fog_color_);
    text_->draw(mat);
    text_->rewind();

    setRenderState(gos_State_Texture, prev_texture);
    setRenderState(gos_State_Filter, prev_filter);

    afterDrawCall();
}

void gosRenderer::flush()
{
}

bool gos_CreateRenderer(graphics::RenderContextHandle ctx_h, graphics::RenderWindowHandle win_h, int w, int h) {

    const bool gpu = gos_render::backend() == gos_render::Backend::GPU;
    gos_render::Device* dev = gos_render::createDevice(gos_render::backend());
    if(!dev) {
        fprintf(stderr, "error: this program was built without the %s renderer\n", gpu ? "SDL3 GPU" : "OpenGL");
        return false;
    }
    if(!dev->init()) {
        fprintf(stderr, "error: the %s renderer cannot start\n", gpu ? "SDL3 GPU" : "OpenGL");
        delete dev;
        return false;
    }
    gos_render::setDevice(dev);

    g_gos_renderer = new gosRenderer(ctx_h, win_h, w, h);
    g_gos_renderer->init();
    return true;
}

void gos_DestroyRenderer() {

    g_gos_renderer->destroy();
    delete g_gos_renderer;
    g_gos_renderer = NULL;

    gos_render::Device* dev = gos_render::device();
    gos_render::setDevice(NULL);
    dev->shutdown();
    delete dev;
}

void gos_RendererBeginFrame() {
    gosASSERT(g_gos_renderer);
    g_gos_renderer->beginFrame();
}

void gos_RendererEndFrame() {
    gosASSERT(g_gos_renderer);
    g_gos_renderer->endFrame();
}

void gos_RendererHandleEvents() {
    gosASSERT(g_gos_renderer);
    g_gos_renderer->handleEvents();
}


gosFont::~gosFont()
{
    if(tex_id_ != INVALID_TEXTURE_ID)
        getGosRenderer()->deleteTexture(tex_id_);
    if(hi_tex_id_ != INVALID_TEXTURE_ID)
        getGosRenderer()->deleteTexture(hi_tex_id_);

    delete[] gi_.glyphs_;
    delete[] hi_gi_.glyphs_;
    delete[] font_name_;
    delete[] font_id_;
}

////////////////////////////////////////////////////////////////////////////////
gosFont* gosFont::load(const char* fontFile) {

    char fname[256];
    char dir[256];
    _splitpath(fontFile, NULL, dir, fname, NULL);
    const std::string originalBase = std::string(dir) + '/' + fname;
    std::string fontBase = originalBase;
    const auto destroyFont = [](gosFont* font) { delete font; };
    std::unique_ptr<gosFont, decltype(destroyFont)> font(new gosFont(), destroyFont);

    // the current language's copy of the font (with its characters), if any
    if (!gos_LanguageIsDefault()) {
        const std::string localizedBase = gos_LanguageFile("fonts/") + fname;
        if (FILE* texture = fopen(gos_ModPathOr((localizedBase + ".bmp").c_str()), "rb")) {
            fclose(texture);
            if (FILE* metrics = fopen(gos_ModPathOr((localizedBase + ".glyph").c_str()), "rb")) {
                fclose(metrics);
                fontBase = localizedBase;
                font->hi_base_ = localizedBase + ".x2";
            }
        }
    }
    const std::string glyphName = fontBase + ".glyph";
    if (!gos_load_glyphs(glyphName.c_str(), font->gi_)) {
        STOP(("Failed to load font glyphs: %s\n", glyphName.c_str()));
        return nullptr;
    }

    const std::string textureName = fontBase + ".bmp";
    auto texture = std::make_unique<gosTexture>(gos_Texture_Alpha, textureName.c_str(),
        0, nullptr, 0, false);
    if (!texture->createHardwareTexture()) {
        STOP(("Failed to create font texture: %s\n", textureName.c_str()));
        return nullptr;
    }
    font->tex_id_ = getGosRenderer()->addTexture(texture.release());

    font->font_name_ = new char[strlen(fname) + 1];
    strcpy(font->font_name_, fname);

    font->font_id_ = new char[strlen(fontFile) + 1];
    strcpy(font->font_id_, fontFile);

    return font.release();

}

const gosGlyphInfo* gosFont::hiRes(DWORD* tex_id)
{
    if (!hi_tried_) {
        hi_tried_ = true;
        const std::string glyphName = hi_base_ + ".glyph";
        const std::string textureName = hi_base_ + ".bmp";
        FILE* f = hi_base_.empty() ? nullptr : fopen(gos_ModPathOr(textureName.c_str()), "rb");
        if (f) {
            fclose(f);
            gosGlyphInfo gi;
            if (gos_load_glyphs(glyphName.c_str(), gi) && gi.num_glyphs_ == gi_.num_glyphs_ &&
                gi.font_line_skip_ == 2 * gi_.font_line_skip_) {
                auto texture = std::make_unique<gosTexture>(gos_Texture_Alpha, textureName.c_str(),
                    0, nullptr, 0, false);
                if (texture->createHardwareTexture()) {
                    hi_tex_id_ = getGosRenderer()->addTexture(texture.release());
                    fprintf(stderr, "[font] big glyphs: %s\n", font_name_ ? font_name_ : "?");
                    hi_gi_ = std::move(gi);
                    gi.glyphs_ = nullptr;
                }
            }
            delete[] gi.glyphs_;
        }
    }
    *tex_id = hi_tex_id_;
    return hi_tex_id_ != INVALID_TEXTURE_ID ? &hi_gi_ : nullptr;
}

uint32_t gosFont::destroy(gosFont* font) {
    uint32_t rc = font->decRef();
    if(0 == rc) {
        delete font;
    }

    return rc;
}

int gosFont::getCharAdvance(int codepoint) const
{
    if (const gosGlyphMetrics* glyph = gi_.find(codepoint))
        return glyph->advance;
    return getMaxCharWidth();
}

const gosGlyphMetrics& gosFont::getGlyphMetrics(int codepoint) const
{
    if (const gosGlyphMetrics* glyph = gi_.find(codepoint))
        return *glyph;
    return gi_.glyphs_[0];
}

////////////////////////////////////////////////////////////////////////////////
// graphics
//
void _stdcall gos_DrawLines(gos_VERTEX* Vertices, int NumVertices)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawLines(Vertices, NumVertices);
}
void _stdcall gos_DrawPoints(gos_VERTEX* Vertices, int NumVertices)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawPoints(Vertices, NumVertices);
}

bool g_disable_quads = true;
void _stdcall gos_DrawQuads(gos_VERTEX* Vertices, int NumVertices)
{
    gosASSERT(g_gos_renderer);
    if(g_disable_quads == false )
        g_gos_renderer->drawQuads(Vertices, NumVertices);
}
void _stdcall gos_DrawTriangles(gos_VERTEX* Vertices, int NumVertices)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawTris(Vertices, NumVertices);
}

void __stdcall gos_GetViewport( float* pViewportMulX, float* pViewportMulY, float* pViewportAddX, float* pViewportAddY )
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->getViewportTransform(pViewportMulX, pViewportMulY, pViewportAddX, pViewportAddY);
}

HGOSFONT3D __stdcall gos_LoadFont( const char* FontFile, DWORD StartLine/* = 0*/, int CharCount/* = 256*/, DWORD TextureHandle/*=0*/)
{

    gosFont* font = getGosRenderer()->findFont(FontFile);
    if(!font) {
        font = gosFont::load(FontFile);
        getGosRenderer()->addFont(font);
    } else {
        font->addRef();
    }

    return font;
}

void __stdcall gos_DeleteFont( HGOSFONT3D FontHandle )
{
    gosASSERT(FontHandle);
    gosFont* font = FontHandle;
    getGosRenderer()->deleteFont(font);
}

DWORD __stdcall gos_NewEmptyTexture( gos_TextureFormat Format, const char* Name, DWORD HeightWidth, DWORD Hints/*=0*/, gos_RebuildFunction pFunc/*=0*/, void *pInstance/*=0*/)
{
    int w = HeightWidth;
    int h = HeightWidth;
    if(HeightWidth&0xffff0000)
    {
        h = HeightWidth >> 16;
        w = HeightWidth & 0xffff;
    }
    gosTexture* ptex = new gosTexture(Format, Hints, w, h, Name);

    if(!ptex->createHardwareTexture()) {
        STOP(("Failed to create texture\n"));
        return INVALID_TEXTURE_ID;
    }

    return g_gos_renderer->addTexture(ptex);
}
DWORD __stdcall gos_NewTextureFromMemory( gos_TextureFormat Format, const char* FileName, BYTE* pBitmap, DWORD Size, DWORD Hints/*=0*/, gos_RebuildFunction pFunc/*=0*/, void *pInstance/*=0*/)
{
    gosASSERT(pFunc == 0);

    gosTexture* ptex = new gosTexture(Format, FileName, Hints, pBitmap, Size, true);
    if(!ptex->createHardwareTexture()) {
        STOP(("Failed to create texture\n"));
        return INVALID_TEXTURE_ID;
    }

    return g_gos_renderer->addTexture(ptex);
}

DWORD __stdcall gos_NewTextureFromFile( gos_TextureFormat Format, const char* FileName, DWORD Hints/*=0*/, gos_RebuildFunction pFunc/*=0*/, void *pInstance/*=0*/)
{
    gosTexture* ptex = new gosTexture(Format, FileName, Hints, NULL, 0, false);
    if(!ptex->createHardwareTexture()) {
        STOP(("Failed to create texture\n"));
        return INVALID_TEXTURE_ID;
    }
    return g_gos_renderer->addTexture(ptex);
}
void __stdcall gos_DestroyTexture( DWORD Handle )
{
    if(!g_gos_renderer) // owners destroyed after the renderer at exit
        return;
    g_gos_renderer->deleteTexture(Handle);
}

void __stdcall gos_LockTexture( DWORD Handle, DWORD MipMapSize, bool ReadOnly, TEXTUREPTR* TextureInfo )
{
    // "Locking" reads the texture back into a CPU-side copy; gos_UnLockTexture
    // uploads it again unless it was locked read-only. Only mip 0 is supported.
    gosASSERT(MipMapSize == 0);
    int mip_level = 0; //func(MipMapSize);

    gosTextureInfo info;
    int pitch = 0;
    gosTexture* ptex = g_gos_renderer->getTexture(Handle);
    ptex->getTextureInfo(&info);
    BYTE* pdata = ptex->Lock(mip_level, ReadOnly, &pitch);

    TextureInfo->pTexture = (DWORD*)pdata;
    TextureInfo->Width = info.width_;
    TextureInfo->Height = info.height_;
    TextureInfo->Pitch = pitch;
    TextureInfo->Type = info.format_;

}

void __stdcall gos_UnLockTexture( DWORD Handle )
{
    gosTexture* ptex = g_gos_renderer->getTexture(Handle);
    ptex->Unlock();

}

void __stdcall gos_UpdateTextureRGBA( DWORD Handle, const void* Pixels )
{
    gosASSERT(g_gos_renderer && Pixels);
    g_gos_renderer->getTexture(Handle)->updateRGBA((const uint8_t*)Pixels);
}

void __stdcall gos_PushRenderStates()
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->pushRenderStates();
} 

void __stdcall gos_PopRenderStates()
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->popRenderStates();
}

void __stdcall gos_RenderIndexedArray( gos_VERTEX* pVertexArray, DWORD NumberVertices, WORD* lpwIndices, DWORD NumberIndices )
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawIndexedTris(pVertexArray, NumberVertices, lpwIndices, NumberIndices);
}

void __stdcall gos_RenderIndexedArray( gos_VERTEX_2UV* pVertexArray, DWORD NumberVertices, WORD* lpwIndices, DWORD NumberIndices )
{
   gosASSERT(0 && "not implemented");
}

void __stdcall gos_RenderIndexedArray(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* mvp)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawIndexedTris(ib, vb, vdecl, mvp);
}

void __stdcall gos_RenderShape(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl, const float* world,
                               const float* wvp, int light_index)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawShape(ib, vb, vdecl, world, wvp, light_index);
}

void __stdcall gos_RenderIndexedArray(HGOSBUFFER ib, HGOSBUFFER vb, HGOSVERTEXDECLARATION vdecl)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawIndexedTris(ib, vb, vdecl);
}

void __stdcall gos_SetRenderState( gos_RenderState RenderState, int Value )
{
    gosASSERT(g_gos_renderer);
    // gos_BlendDecal mode is not suported (currently texture color always modulated with vertex color)
    g_gos_renderer->setRenderState(RenderState, Value);
}

void __stdcall gos_SetScreenMode( DWORD Width, DWORD Height, DWORD bitDepth/*=16*/, DWORD Device/*=0*/, bool disableZBuffer/*=0*/, bool AntiAlias/*=0*/, bool RenderToVram/*=0*/, bool GotoFullScreen/*=0*/, int DirtyRectangle/*=0*/, bool GotoWindowMode/*=0*/, bool EnableStencil/*=0*/, DWORD Renderer/*=0*/)
{
    gosASSERT(g_gos_renderer);
    gosASSERT((GotoFullScreen && !GotoWindowMode) || (!GotoFullScreen&&GotoWindowMode) || (!GotoFullScreen&&!GotoWindowMode));

    g_gos_renderer->setScreenMode(Width, Height, bitDepth, GotoFullScreen, AntiAlias);
}

void __stdcall gos_SetupViewport( bool FillZ, float ZBuffer, bool FillBG, DWORD BGColor, float top, float left, float bottom, float right, bool ClearStencil/*=0*/, DWORD StencilValue/*=0*/)
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->setupViewport(FillZ, ZBuffer, FillBG, BGColor, top, left, bottom, right, ClearStencil, StencilValue);
}


void __stdcall gos_SetRenderViewport(float x, float y, float w, float h)
{
    gosASSERT(g_gos_renderer);
	g_gos_renderer->setRenderViewport(vec4(x, y, w, h));
}

void __stdcall gos_GetRenderViewport(float* x, float* y, float* w, float* h)
{
    gosASSERT(x && y && w && h);
    gosASSERT(g_gos_renderer);
	vec4 vp = g_gos_renderer->getRenderViewport();
	*x = vp.x;
	*y = vp.y;
	*w = vp.z;
	*h = vp.w;
}


void __stdcall gos_TextDraw( const char *Message, ... )
{

	if (!Message || !strlen(Message)) {
        SPEW(("GRAPHICS", "Trying to draw zero legth string\n"));
        return;
    }

	va_list	ap;
    va_start(ap, Message);

    static const int MAX_TEXT_LEN = 4096;
	char text[MAX_TEXT_LEN] = {0};

	vsnprintf(text, MAX_TEXT_LEN - 1, Message, ap);

	size_t len = strlen(text);
	text[len] = '\0';

    va_end(ap);

    // MC2_TEST_SHOW_TEXT=<part>[|<part>...] (tests): reports the first drawn
    // text that contains each part ("=<text>": that is the whole text), so a
    // test sees which text is on the screen
    static std::vector<std::string> show = [] {
        std::vector<std::string> parts;
        const char* v = gos_Env(GosEnv::TEST_SHOW_TEXT);
        for (std::string rest = v ? v : ""; !rest.empty();) {
            const size_t bar = rest.find('|');
            if (bar)
                parts.push_back(rest.substr(0, bar));
            rest = bar == std::string::npos ? std::string() : rest.substr(bar + 1);
        }
        return parts;
    }();
    for (size_t i = 0; i < show.size(); ++i) {
        const std::string& part = show[i];
        if (part[0] == '=' ? part.compare(1, std::string::npos, text) == 0 : strstr(text, part.c_str()) != nullptr) {
            fprintf(stderr, "[text] shown: %s\n", text);
            show.erase(show.begin() + i);
            break;
        }
    }

    gosASSERT(g_gos_renderer);
    g_gos_renderer->drawText(text);
}

// Corners go clockwise: (Left,Top) (Right,Top) (Right,Bottom) (Left,Bottom).
void __stdcall gos_TextDrawBackground( int Left, int Top, int Right, int Bottom, DWORD Color )
{
    gosASSERT(g_gos_renderer);


    gos_VERTEX v[4];
    v[0].x = (float)Left;
    v[0].y = (float)Top;
    v[0].z = 0;
	v[0].argb = Color;
	v[0].frgb = 0;
	v[0].u = 0;	
	v[0].v = 0;	
    memcpy(&v[1], &v[0], sizeof(gos_VERTEX));
    memcpy(&v[2], &v[0], sizeof(gos_VERTEX));
    memcpy(&v[3], &v[0], sizeof(gos_VERTEX));
    v[1].x = (float)Right;
    v[1].u = 1.0f;

    v[2].x = (float)Right;
    v[2].y = (float)Bottom;
    v[2].u = 1.0f;
    v[2].v = 1.0f;

    v[3].y = (float)Bottom;
    v[3].v = 1.0f;

    if(g_disable_quads == false )
        g_gos_renderer->drawQuads(v, 4);
}

void __stdcall gos_TextSetAttributes( HGOSFONT3D FontHandle, DWORD Foreground, float Size, bool WordWrap, bool Proportional, bool Bold, bool Italic, DWORD WrapType/*=0*/, bool DisableEmbeddedCodes/*=0*/)
{
    gosASSERT(g_gos_renderer);

    gosTextAttribs& ta = g_gos_renderer->getTextAttributes();
    ta.FontHandle = FontHandle;
    ta.Foreground = Foreground;
    ta.Size = Size;
    ta.WordWrap = WordWrap;
    ta.Proportional = Proportional;
    ta.Bold = Bold;
    ta.Italic = Italic;
    ta.WrapType = WrapType;
    ta.DisableEmbeddedCodes = DisableEmbeddedCodes;
}

void __stdcall gos_TextSetPosition( int XPosition, int YPosition )
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->setTextPos(XPosition, YPosition);
}

void __stdcall gos_TextSetRegion( int Left, int Top, int Right, int Bottom )
{
    gosASSERT(g_gos_renderer);
    g_gos_renderer->setTextRegion(Left, Top, Right, Bottom);
}

DWORD __stdcall gos_TextWrappedHeight(const char* text, int regionWidth)
{
    const gosFont* font = g_gos_renderer->getTextAttributes().FontHandle;
    return calcTextHeight(text, static_cast<int>(strlen(text)), font, regionWidth) * font->getMaxCharHeight();
}

DWORD __stdcall gos_TextCjkWrappedHeight(const char* text, int regionWidth)
{
    const char* cursor = text;
    size_t remaining = strlen(text);
    while (remaining) {
        if (isCjk(nextTextCodepoint(cursor, remaining)))
            return gos_TextWrappedHeight(text, regionWidth);
    }
    return 0;
}

void __stdcall gos_TextStringLength( DWORD* Width, DWORD* Height, const char *fmt, ... )
{
    gosASSERT(Width && Height);

    if(!fmt) {
        SPEW(("GRAPHICS", "No text to calculate length!"));
        *Width = 1;
        *Height = 1;
        return;
    }

    const int   MAX_TEXT_LEN = 4096;
	char        text[MAX_TEXT_LEN] = {0};
	va_list	    ap;

    va_start(ap, fmt);
	vsnprintf(text, MAX_TEXT_LEN - 1, fmt, ap);
    va_end(ap);

	size_t len = strlen(text);
    text[len] = '\0';

    const gosTextAttribs& ta = g_gos_renderer->getTextAttributes();
    const gosFont* font = ta.FontHandle;
    gosASSERT(font);

    int num_newlines = 0;
    int max_width = 0;
    int cur_width = 0;
    const char* txtptr = text;

    while (len) {
        const int codepoint = nextTextCodepoint(txtptr, len);
        if (codepoint == '\n') {
            num_newlines++;
            max_width = max_width > cur_width ? max_width : cur_width;
            cur_width = 0;
        } else {
            const int cw = font->getCharAdvance(codepoint);
            cur_width += cw;
        }
    }
    max_width = max_width > cur_width ? max_width : cur_width;

    *Width = max_width;
    *Height = (num_newlines + 1) * font->getMaxCharHeight();
}

////////////////////////////////////////////////////////////////////////////////
size_t __stdcall gos_GetMachineInformation( MachineInfo mi, int Param1/*=0*/, int Param2/*=0*/, int Param3/*=0*/, int Param4/*=0*/)
{
    // Values the game only uses to pick default detail settings; modern GPUs
    // exceed all of the original thresholds, so report generous constants.
    if(mi == gos_Info_GetDeviceLocalMemory)
        return 1024*1024*1024;
    if(mi == gos_Info_GetDeviceAGPMemory)
        return 512*1024*1024; 
    if (mi == gos_Info_CanMultitextureDetail)
        return true;
    if(mi == gos_Info_NumberDevices)
        return 1;
    if(mi == gos_Info_GetDeviceName)
        return (size_t)gos_render::device()->name();
    if(mi == gos_Info_ValidMode) {
        int xres = Param2;
        int yres = Param3;
        int bpp = Param4;
        // before the window exists, fall back to the primary display
        const int display = g_gos_renderer ? gos_GetWindowDisplayIndex() : -1;
        return graphics::is_mode_supported(display, xres, yres, bpp) ? 1 : 0;
    }
    if(mi == gos_Info_GetIMECaretStatus)
        return 1;

    return 0;
}

int gos_GetWindowDisplayIndex()
{   
    gosASSERT(g_gos_renderer);
    
    return graphics::get_window_display_index(g_gos_renderer->getRenderContextHandle());
}

int gos_GetNumDisplayModes(int DisplayIndex)
{
    return graphics::get_num_display_modes(DisplayIndex);
}

bool gos_GetDisplayModeByIndex(int DisplayIndex, int ModeIndex, int* XRes, int* YRes, int* BitDepth)
{
    return graphics::get_display_mode_by_index(DisplayIndex, ModeIndex, XRes, YRes, BitDepth);
}


////////////////////////////////////////////////////////////////////////////////
// GPU Buffers management code
////////////////////////////////////////////////////////////////////////////////

static gos_render::BufferKind toBufferKind(gosBUFFER_TYPE type)
{
	switch (type)
	{
		case gosBUFFER_TYPE::VERTEX: return gos_render::BufferKind::Vertex;
		case gosBUFFER_TYPE::INDEX: return gos_render::BufferKind::Index;
		case gosBUFFER_TYPE::UNIFORM: return gos_render::BufferKind::Uniform;
		default:
			gosASSERT(0 && "unknown buffer type");
	}
	return gos_render::BufferKind::Vertex;
}

static gos_render::BufferUsage toBufferUsage(gosBUFFER_USAGE usage)
{
	switch (usage)
	{
		case gosBUFFER_USAGE::STREAM_DRAW: return gos_render::BufferUsage::Stream;
		case gosBUFFER_USAGE::STATIC_DRAW: return gos_render::BufferUsage::Static;
		case gosBUFFER_USAGE::DYNAMIC_DRAW: return gos_render::BufferUsage::Dynamic;
		default:
			gosASSERT(0 && "unknown buffer usage");
	}
	return gos_render::BufferUsage::Dynamic;
}

gosBuffer* __stdcall gos_CreateBuffer(gosBUFFER_TYPE type, gosBUFFER_USAGE usage, int element_size, uint32_t count, void* buffer_data)
{
	gosBuffer* pbuffer = new gosBuffer();
	pbuffer->buffer_ = gos_render::device()->createBuffer(toBufferKind(type), toBufferUsage(usage),
	                                                       buffer_data, (size_t)element_size * count);
	pbuffer->element_size_ = element_size;
	pbuffer->count_ = count;
	pbuffer->type_ = type;
	pbuffer->usage_ = usage;
	if(buffer_data && type != gosBUFFER_TYPE::UNIFORM)
		pbuffer->cpu_.assign((const uint8_t*)buffer_data, (const uint8_t*)buffer_data + (size_t)element_size * count);

    gosASSERT(g_gos_renderer);
	g_gos_renderer->addBuffer(pbuffer);

	return pbuffer;
}

uint32_t gos_GetBufferSizeBytes(HGOSBUFFER buffer)
{
	gosASSERT(buffer);
    return buffer->element_size_ * buffer->count_;
}

void __stdcall gos_DestroyBuffer(gosBuffer* buffer)
{
	gosASSERT(buffer);
	if (buffer == g_light_buffer) {
		g_light_buffer = nullptr;
		g_light_bytes = 0;
	}
    gosASSERT(g_gos_renderer);
	bool rv = g_gos_renderer->deleteBuffer(buffer);
    (void)rv;
	gos_render::device()->destroyBuffer(buffer->buffer_); // used to leak
	delete buffer;
}

void __stdcall gos_BindBufferBase(gosBuffer* buffer, uint32_t slot)
{
	gosASSERT(buffer);

	gosASSERT(buffer->type_ == gosBUFFER_TYPE::UNIFORM);
	gos_render::device()->bindUniformBuffer((int)slot, buffer->buffer_);
	if (slot == LIGHT_DATA_ATTACHMENT_SLOT && g_light_buffer != buffer) {
		g_light_buffer = buffer;
		g_light_bytes = (size_t)buffer->element_size_ * buffer->count_;
	}
}

void __stdcall gos_UpdateBuffer(HGOSBUFFER buffer, void* data, size_t offset, size_t num_bytes)
{
	gosASSERT(buffer);
    gosASSERT(buffer->element_size_ * buffer->count_ >= num_bytes);
	(void)offset; // whole buffer replaced, as before
	g_gos_renderer->flushBatch(); // pending draws see the old contents
	gos_render::device()->updateBuffer(buffer->buffer_, toBufferKind(buffer->type_), data, num_bytes);
	if(buffer == g_light_buffer)
		g_light_bytes = num_bytes;
	if(buffer->type_ != gosBUFFER_TYPE::UNIFORM)
		buffer->cpu_.assign((const uint8_t*)data, (const uint8_t*)data + num_bytes);
}

HGOSVERTEXDECLARATION __stdcall gos_CreateVertexDeclaration(gosVERTEX_FORMAT_RECORD* records, int count)
{
	gosASSERT(records && count > 0);
    gosASSERT(g_gos_renderer);
	gosVertexDeclaration* vdecl = gosVertexDeclaration::create(records, count);
	g_gos_renderer->addVertexDeclaration(vdecl);
	return vdecl;
}

void __stdcall gos_DestroyVertexDeclaration(HGOSVERTEXDECLARATION vdecl)
{
	gosASSERT(vdecl);
    gosASSERT(g_gos_renderer);
	bool rv = g_gos_renderer->deleteVertexDeclaration(vdecl);
    (void)rv;
	gosVertexDeclaration::destroy(vdecl);

}

HGOSRENDERMATERIAL __stdcall gos_getRenderMaterial(const char* material)
{
	gosASSERT(material);
	gosASSERT(g_gos_renderer);
	return g_gos_renderer->getRenderMaterial(material);
}

void __stdcall gos_ApplyRenderMaterial(HGOSRENDERMATERIAL material)
{
	gosASSERT(material);

	//setup commoin stuff
	gos_SetCommonMaterialParameters(material);

	material->apply();
	material->setSamplerUnit(gosMesh::s_tex1, 0);
	material->setUniformBlock("lights_data", 0);
}

void __stdcall gos_SetRenderMaterialParameterFloat4(HGOSRENDERMATERIAL material, const char* name, const float* v)
{
	gosASSERT(material);
	gosASSERT(v);
	material->getShader()->setFloat4(name, v);
}

void __stdcall gos_SetRenderMaterialParameterMat4(HGOSRENDERMATERIAL material, const char* name, const float* m)
{
	gosASSERT(material);
	gosASSERT(m);
	material->getShader()->setMat4(name, m);
}

void __stdcall gos_SetRenderMaterialUniformBlockBindingPoint(HGOSRENDERMATERIAL material, const char* name, uint32_t slot)
{
	gosASSERT(material && name);
	material->setUniformBlock(name, slot);
}

void __stdcall gos_SetCommonMaterialParameters(HGOSRENDERMATERIAL material)
{
	gosASSERT(material);
	gosASSERT(g_gos_renderer);

	const mat4& projection = getGosRenderer()->getProj2Screen();
	const vec4& vp = getGosRenderer()->getRenderViewport();

	// TODO: make typed parameters !!!!!!!!!!!!!!! not just float* pointers, helps track errors
	gos_SetRenderMaterialParameterMat4(material, "projection_", projection);
	gos_SetRenderMaterialParameterFloat4(material, "vp", vp);
}


#include "gameos_graphics_debug.cpp"
