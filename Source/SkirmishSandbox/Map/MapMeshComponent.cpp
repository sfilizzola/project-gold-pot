#include "Map/MapMeshComponent.h"
#include "Hash/Blake3.h"

void UMapMeshComponent::GetMeshId(FString& OutMeshId)
{
    FBlake3 Hash;
    for (int32 i = 0; i < GetNumSections(); ++i)
    {
        const FProcMeshSection* Section = GetProcMeshSection(i);
        if (!Section->bEnableCollision) { continue; }
        // The section number is the triangles' material index, so it is part of the cooked data.
        Hash.Update(&i, sizeof(i));
        for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer) { Hash.Update(&Vertex.Position, sizeof(Vertex.Position)); }
        Hash.Update(Section->ProcIndexBuffer.GetData(), Section->ProcIndexBuffer.Num() * sizeof(uint32));
    }
    OutMeshId = TEXT("MapMesh") + LexToString(Hash.Finalize());
}
