// Fill out your copyright notice in the Description page of Project Settings.


#include "Types/AlchemyInstallerWorkflowDataAsset.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UAlchemyInstallerWorkflowDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (WorkflowPhases.Contains(EAlchemyInstallPhase::PreLoading) ||
		WorkflowPhases.Contains(EAlchemyInstallPhase::Loading))
	{
		Context.AddError(FText::FromString(
			TEXT("PreLoading and Loading are non-interactive boot phases and must be configured in 'Boot Phases (Display Only)', not inside 'Workflow Phases'.")));
		Result = EDataValidationResult::Invalid;
	}

	if (LoadingConfig.LoadingWidgetClass.IsNull())
	{
		Context.AddWarning(FText::FromString(TEXT("LoadingConfig.LoadingWidgetClass is unset; the Stage 2 Loading phase will have no styled widget.")));
	}

	return Result;
}
#endif