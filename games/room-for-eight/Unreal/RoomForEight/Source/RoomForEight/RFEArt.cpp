#include "RFEArt.h"
#include "RoomForEight.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/MemoryReader.h"
#include "StaticMeshAttributes.h"

/** Layout: "RFE1", slot count, slot names, vertex count, index count, then positions, normals, UVs, colours, indices and one slot byte per triangle. */
bool URFEArt::BuildMesh(UStaticMesh* Mesh, const FString& File, bool bNanite, bool bSolid)
{
#if WITH_EDITOR
	TArray<uint8> Bytes;
	if (!Mesh || !FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() < 16 || FMemory::Memcmp(Bytes.GetData(), "RFE1", 4) != 0) { return false; }
	FMemoryReader Read(Bytes);
	Read.Seek(4);
	int32 SlotCount = 0, VertexCount = 0, IndexCount = 0;
	Read << SlotCount;
	TArray<FStaticMaterial> Slots;
	for (int32 i = 0; i < SlotCount; ++i)
	{
		int32 Length = 0;
		Read << Length;
		TArray<ANSICHAR> Name;
		Name.SetNumZeroed(Length + 1);
		Read.Serialize(Name.GetData(), Length);
		const FString Slot(Name.GetData());
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), *Slot, *Slot));
		if (!Material) { UE_LOG(LogRFE, Error, TEXT("No material for slot %s in %s"), *Slot, *File); }
		Slots.Add(FStaticMaterial(Material, FName(*Slot), FName(*Slot)));
	}
	Read << VertexCount;
	Read << IndexCount;
	TArray<FVector3f> Positions, Normals;
	TArray<FVector2f> UVs;
	TArray<FColor> Colors;
	TArray<int32> Indices;
	TArray<uint8> TriangleSlots;
	Positions.SetNumUninitialized(VertexCount);
	Normals.SetNumUninitialized(VertexCount);
	UVs.SetNumUninitialized(VertexCount);
	Colors.SetNumUninitialized(VertexCount);
	Indices.SetNumUninitialized(IndexCount);
	TriangleSlots.SetNumUninitialized(IndexCount / 3);
	Read.Serialize(Positions.GetData(), VertexCount * sizeof(FVector3f));
	Read.Serialize(Normals.GetData(), VertexCount * sizeof(FVector3f));
	Read.Serialize(UVs.GetData(), VertexCount * sizeof(FVector2f));
	Read.Serialize(Colors.GetData(), VertexCount * sizeof(FColor));
	Read.Serialize(Indices.GetData(), IndexCount * sizeof(int32));
	Read.Serialize(TriangleSlots.GetData(), IndexCount / 3);
	if (Read.IsError()) { return false; }

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	Description.ReserveNewVertices(VertexCount);
	Description.ReserveNewVertexInstances(VertexCount);
	Description.ReserveNewTriangles(IndexCount / 3);
	TArray<FPolygonGroupID> Groups;
	for (const FStaticMaterial& Slot : Slots)
	{
		Groups.Add(Description.CreatePolygonGroup());
		Attributes.GetPolygonGroupMaterialSlotNames()[Groups.Last()] = Slot.MaterialSlotName;
	}
	TArray<FVertexInstanceID> Corners;
	Corners.Reserve(VertexCount);
	for (int32 i = 0; i < VertexCount; ++i)
	{
		const FVertexID V = Description.CreateVertex();
		Attributes.GetVertexPositions()[V] = Positions[i];
		const FVertexInstanceID C = Description.CreateVertexInstance(V);
		Attributes.GetVertexInstanceNormals()[C] = Normals[i];
		Attributes.GetVertexInstanceUVs().Set(C, 0, UVs[i]);
		// Stored as plain masks. The mesh builder encodes to sRGB, so decode first.
		Attributes.GetVertexInstanceColors()[C] = FVector4f(FLinearColor(Colors[i]));
		Corners.Add(C);
	}
	for (int32 i = 0; i + 2 < IndexCount; i += 3)
	{
		const FVertexInstanceID Triangle[] = { Corners[Indices[i]], Corners[Indices[i + 1]], Corners[Indices[i + 2]] };
		Description.CreateTriangle(Groups[TriangleSlots[i / 3]], Triangle);
	}

	Mesh->Modify();
	Mesh->SetNumSourceModels(1);
	FMeshBuildSettings& Settings = Mesh->GetSourceModel(0).BuildSettings;
	Settings.bRecomputeNormals = false;
	Settings.bRecomputeTangents = true;
	Settings.bUseMikkTSpace = true;
	Settings.bRemoveDegenerates = true;
	Settings.bGenerateLightmapUVs = false;
	Settings.bUseFullPrecisionUVs = true;
	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
	Nanite.bEnabled = bNanite;
	// Collision comes from the fallback, so a solid mesh keeps all of it.
	if (bSolid) { Nanite.FallbackTarget = ENaniteFallbackTarget::PercentTriangles; Nanite.FallbackPercentTriangles = 1.f; }
	Mesh->SetNaniteSettings(Nanite);
	Mesh->SetStaticMaterials(Slots);
	Mesh->GetSectionInfoMap().Clear();
	for (int32 i = 0; i < Slots.Num(); ++i) { Mesh->GetSectionInfoMap().Set(0, i, FMeshSectionInfo(i)); }
	Mesh->CreateMeshDescription(0, MoveTemp(Description));
	Mesh->CommitMeshDescription(0);
	Mesh->CreateBodySetup();
	Mesh->GetBodySetup()->CollisionTraceFlag = bSolid ? CTF_UseComplexAsSimple : CTF_UseDefault;
	Mesh->SetLightingGuid();
	Mesh->Build(true);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
