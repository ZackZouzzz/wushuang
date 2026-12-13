#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// Flat-shaded triangles for the battlements and loose pieces of masonry.
// Vertex alpha controls the ember emission in M_Court_Masonry.
struct FPoyingStoneMesh
{
    TArray<FVector> Vertices, Normals;
    TArray<FLinearColor> Colors;
    TArray<int32> Indices;

    void Face(const FVector& A, const FVector& B, const FVector& C, FLinearColor Color)
    {
        const int32 N = Vertices.Num();
        const FVector Normal = FVector::CrossProduct(C-A,B-A).GetSafeNormal();
        Vertices.Append({A,B,C});
        Normals.Append({Normal,Normal,Normal});
        Colors.Append({Color,Color,Color});
        Indices.Append({N,N+1,N+2});
    }

    void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, FLinearColor Color)
    {
        Face(A,B,C,Color);
        Face(C,D,A,Color);
    }

    void Submit(UProceduralMeshComponent& Mesh) const
    {
        Mesh.CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,{},Colors,{},false,false);
    }
};
