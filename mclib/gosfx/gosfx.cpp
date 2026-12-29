//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"gosfxheaders.hpp"

//'GFX#'
static const uint32_t gosFX_fourccGFX = 0x47465823;

HGOSHEAP
	gosFX::Heap = NULL;

static Stuff::LinearMatrix4D
	Effect_Into_Motion_data(true),
	Effect_Against_Motion_data(true);
const Stuff::LinearMatrix4D&
	gosFX::Effect_Into_Motion = Effect_Into_Motion_data;
const Stuff::LinearMatrix4D&
	gosFX::Effect_Against_Motion = Effect_Against_Motion_data;

//-----------------------------------------------------------------------------
//
void
	gosFX::InitializeClasses()
{
	Verify((int)FirstFreegosFXClassID <= (int)Stuff::LastgosFXClassID);

	Verify(!Heap);
	Heap = gos_CreateMemoryHeap("gosFX");
	Check_Pointer(Heap);
	gos_PushCurrentHeap(Heap);

	Effect::InitializeClass();
	ParticleCloud::InitializeClass();
	PointCloud::InitializeClass();
	SpinningCloud::InitializeClass();
	ShardCloud::InitializeClass();
	ShapeCloud::InitializeClass();
	PertCloud::InitializeClass();
	CardCloud::InitializeClass();
	EffectCloud::InitializeClass();
	Singleton::InitializeClass();
	Card::InitializeClass();
	Shape::InitializeClass();
	Tube::InitializeClass();
	DebrisCloud::InitializeClass();
	PointLight::InitializeClass();

	EffectLibrary::InitializeClass();

	Effect_Into_Motion_data(1,1) = 0.0f;
	Effect_Into_Motion_data(1,2) = 1.0f;
	Effect_Into_Motion_data(2,1) = -1.0f;
	Effect_Into_Motion_data(2,2) = 0.0f;

	Effect_Against_Motion_data(1,1) = 0.0f;
	Effect_Against_Motion_data(1,2) = -1.0f;
	Effect_Against_Motion_data(2,1) = 1.0f;
	Effect_Against_Motion_data(2,2) = 0.0f;

	gos_PopCurrentHeap();
}

//-----------------------------------------------------------------------------
//
void
	gosFX::TerminateClasses()
{
	// make sure these were actually initialized
	if ( !DebrisCloud::DefaultData )
		return;

	EffectLibrary::TerminateClass();

	PointLight::TerminateClass();
	DebrisCloud::TerminateClass();
	Tube::TerminateClass();
	Shape::TerminateClass();
	Card::TerminateClass();
	Singleton::TerminateClass();
	EffectCloud::TerminateClass();
	CardCloud::TerminateClass();
	PertCloud::TerminateClass();
	ShapeCloud::TerminateClass();
	ShardCloud::TerminateClass();
	SpinningCloud::TerminateClass();
	PointCloud::TerminateClass();
	ParticleCloud::TerminateClass();
	Effect::TerminateClass();

	Check_Pointer(Heap);
	gos_DestroyMemoryHeap(Heap,true);
	Heap = NULL;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//
int
	gosFX::ReadGFXVersion(Stuff::MemoryStream *erf_stream)
{
	Check_Object(erf_stream);

	int erf_signature;
	*erf_stream >> erf_signature;
	Verify(erf_signature == gosFX_fourccGFX);
	int version;
	*erf_stream >> version;
	if (version > CurrentGFXVersion)
		STOP(("Application must be rebuilt to use this version of GFX data"));
	return version;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//
void
	gosFX::WriteGFXVersion(Stuff::MemoryStream *erf_stream)
{
	Check_Object(erf_stream);
	// gosFX_fourccGFX is the portable spelling of the multi-char literal 'GFX#'
	*erf_stream << gosFX_fourccGFX << static_cast<int>(CurrentGFXVersion);
}
