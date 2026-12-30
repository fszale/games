#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RFEArt.generated.h"

class UStaticMesh;

/** Editor half of Tools/make_art.py. Turns the generated geometry files into static mesh assets. */
UCLASS()
class URFEArt : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Fills Mesh from a .rfemesh file. Material slots keep their names and take /Game/Materials/<slot>.
	 * Solid meshes use their triangles as collision. Does nothing outside the editor.
	 */
	UFUNCTION(BlueprintCallable, Category = "Room for Eight")
	static bool BuildMesh(UStaticMesh* Mesh, const FString& File, bool bNanite, bool bSolid);
};
