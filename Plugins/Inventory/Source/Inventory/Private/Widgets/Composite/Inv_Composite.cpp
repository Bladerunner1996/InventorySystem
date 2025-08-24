// Fill out your copyright notice in the Description page of Project Settings.


#include "Widgets/Composite/Inv_Composite.h"

#include "Blueprint/WidgetTree.h"

void UInv_Composite::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		UInv_CompositeBase* CompositeWidget = Cast<UInv_CompositeBase>(Widget);
		if (IsValid(CompositeWidget))
		{
			Children.Add(CompositeWidget);    // 将所有继承自UInv_CompositeBase的widget添加到Children数组中
			CompositeWidget->Collapse();
		}
	});
}

void UInv_Composite::ApplyFunction(FuncType Function)
{
	for (auto& Child : Children)
	{
		Child->ApplyFunction(Function);   // 调用每个子组件的ApplyFunction函数, 做Function操作
	}
}

void UInv_Composite::Collapse()
{
	for (auto& Child : Children)
	{
		Child->Collapse();   // 调用每个子组件的Collapse函数, 折叠所有子组件
	}
}
