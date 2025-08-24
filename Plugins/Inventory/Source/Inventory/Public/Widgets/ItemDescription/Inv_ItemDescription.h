// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/Composite/Inv_Composite.h"
#include "Inv_ItemDescription.generated.h"

class USizeBox;
/**
 * ItemDescription继承自复合组件
 */
UCLASS()
class INVENTORY_API UInv_ItemDescription : public UInv_Composite
{
	GENERATED_BODY()

public:

	FVector2D GetBoxSize() const;
	// virtual void SetVisibility(ESlateVisibility InVisibility) override;   // 这里被误注释掉了，所以描述菜单多出来的项切item时会有bug
	
private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox;
};
