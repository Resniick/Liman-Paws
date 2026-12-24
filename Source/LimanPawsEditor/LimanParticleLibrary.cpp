#include "LimanParticleLibrary.h"

#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "NiagaraEmitter.h"
#include "NiagaraExternalSystemEditorUtilities.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"

namespace LimanParticles
{
	using FUtilities = UNiagaraExternalEditUtilities;

	/** What kind of value a thing about a particle is. Anything not listed is a single number. */
	FNiagaraTypeDefinition TypeOf(FName Name)
	{
		static const TMap<FName, FNiagaraTypeDefinition> Types = {
			{ "Particles.Position", FNiagaraTypeDefinition::GetPositionDef() },
			{ "Particles.Velocity", FNiagaraTypeDefinition::GetVec3Def() },
			{ "Particles.SpriteFacing", FNiagaraTypeDefinition::GetVec3Def() },
			{ "Particles.SpriteAlignment", FNiagaraTypeDefinition::GetVec3Def() },
			{ "Particles.SpriteSize", FNiagaraTypeDefinition::GetVec2Def() },
			{ "Particles.Color", FNiagaraTypeDefinition::GetColorDef() } };
		const FNiagaraTypeDefinition* Found = Types.Find(Name);
		return Found ? *Found : FNiagaraTypeDefinition::GetFloatDef();
	}

	void SetInput(const FNiagaraExt_StackItemReference& Module, FName Input, const FNiagaraExt_StackInputValue& Value, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackItemReference Where = Module;
		Where.InputNameStack = { Input };
		const int32 Before = Context.Errors.Num();
		FUtilities::SetStackInputData(Where, Value, Context);
		if (Context.Errors.Num() == Before) { return; }

		// Say what could have been set instead.
		FNiagaraExt_ModuleTopology Topology;
		FUtilities::GetModuleTopology(Module, Topology, Context);
		const FString Names = FString::JoinBy(Topology.Inputs, TEXT(", "), [](const FNiagaraExt_StackInputTopology& One)
		{
			return One.Name.ToString() + (One.bIsVisible ? TEXT("") : TEXT(" (hidden)"));
		});
		Context.Error(FText::FromString(FString::Printf(TEXT("%s %s has: %s"), *Module.EmitterName.ToString(), *Module.ModuleName.ToString(), *Names)));
	}

	void SetCode(const FNiagaraExt_StackItemReference& Module, FName Input, const FString& Code, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackInputValue Value;
		Value.InitializeAs<FNiagaraExt_StackInputData_HlslExpression>().HlslExpression = Code;
		SetInput(Module, Input, Value, Context);
	}

	/** Chooses by the name an editor would show. */
	void SetChoice(const FNiagaraExt_StackItemReference& Module, const TCHAR* EnumPath, FName Input, const TCHAR* Choice, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackInputValue Value;
		FNiagaraExt_StackInputData_Enum& Data = Value.InitializeAs<FNiagaraExt_StackInputData_Enum>();
		Data.Enum = LoadObject<UEnum>(nullptr, EnumPath);
		Data.DisplayName = FText::FromString(Choice);
		SetInput(Module, Input, Value, Context);
	}

	void AddCode(const FNiagaraExt_StackItemReference& Script, const TMap<FName, FString>& Lines, FNiagaraExternalEditContext& Context)
	{
		for (const TPair<FName, FString>& Line : Lines) // Each in a step of its own, so that it sees what the one before did.
		{
			FNiagaraExt_SetParameterEntry Entry;
			Entry.Variable.Name = Line.Key;
			Entry.Variable.Type = TypeOf(Line.Key);
			FNiagaraExt_ModuleTopology Made;
			FUtilities::AddSetParametersModule(Script, { Entry }, Made, Context);
			if (Made.Inputs.IsEmpty())
			{
				Context.Error(FText::FromString(Line.Key.ToString() + TEXT(" could not be set")));
				continue;
			}
			FNiagaraExt_StackItemReference Module = Script;
			Module.ModuleName = Made.ModuleName;
			SetCode(Module, Made.Inputs[0].Name, Line.Value, Context);
		}
	}

	void AddSpawning(const FNiagaraExt_StackItemReference& Script, const TCHAR* ModulePath, FName Input, const FString& Amount, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_ModuleTopology Made;
		FUtilities::AddModule(Script, LoadObject<UNiagaraScript>(nullptr, ModulePath), Made, Context);
		FNiagaraExt_StackItemReference Module = Script;
		Module.ModuleName = Made.ModuleName;
		SetCode(Module, Input, Amount, Context);
	}

	const TCHAR* const Loops = TEXT("/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions");

	/** Adds an emitter that keeps its own time. The settings for that only show in a context made afterwards. */
	void AddEmitter(UNiagaraSystem* System, FName Name, TArray<FText>& Wrong)
	{
		FNiagaraExternalEditContext Context(System);
		FNiagaraExt_EmitterTopology Emitter;
		FUtilities::AddEmitter(LoadObject<UNiagaraEmitter>(nullptr, TEXT("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal")), Name, Emitter, Context);
		if (!Context.HasErrors())
		{
			const FNiagaraExt_StackItemReference State(System, Name, "EmitterUpdateScript", "EmitterState");
			SetChoice(State, TEXT("/Niagara/Enums/ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode"), "Life Cycle Mode", TEXT("Self"), Context);
		}
		Wrong.Append(Context.Errors);
	}

	void AddKind(UNiagaraSystem* System, const FLimanParticles& Kind, TArray<FText>& Wrong)
	{
		AddEmitter(System, Kind.Name, Wrong);
		if (!Wrong.IsEmpty()) { return; }

		FNiagaraExternalEditContext Context(System);
		const FNiagaraExt_StackItemReference Update(System, Kind.Name, "EmitterUpdateScript");
		const FNiagaraExt_StackItemReference State(System, Kind.Name, "EmitterUpdateScript", "EmitterState");
		SetChoice(State, Loops, "Loop Behavior", Kind.Seconds > 0.f ? TEXT("Once") : TEXT("Infinite"), Context);
		if (Kind.Seconds > 0.f)
		{
			SetCode(State, "Loop Duration", FString::SanitizeFloat(Kind.Seconds), Context);
		}
		if (Kind.Burst > 0)
		{
			AddSpawning(Update, TEXT("/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous"), "Spawn Count", FString::FromInt(Kind.Burst), Context);
		}
		if (Kind.Rate > 0.f)
		{
			AddSpawning(Update, TEXT("/Niagara/Modules/Emitter/SpawnRate.SpawnRate"), "SpawnRate", FString::SanitizeFloat(Kind.Rate), Context);
		}
		AddCode(FNiagaraExt_StackItemReference(System, Kind.Name, "ParticleSpawnScript"), Kind.Born, Context);
		AddCode(FNiagaraExt_StackItemReference(System, Kind.Name, "ParticleUpdateScript"), Kind.Lives, Context);
		Wrong.Append(Context.Errors);
	}

	bool Dress(UNiagaraSystem& System, const FLimanParticles& Kind)
	{
		for (FNiagaraEmitterHandle& Handle : System.GetEmitterHandles())
		{
			FVersionedNiagaraEmitterData* Data = Handle.GetName() == Kind.Name ? Handle.GetEmitterData() : nullptr;
			if (!Data) { continue; }
			Data->bLocalSpace = Kind.bTogether;
			Data->CalculateBoundsMode = ENiagaraEmitterCalculateBoundMode::Fixed;
			Data->FixedBounds = FBox(-Kind.Reach, Kind.Reach);
			for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
			{
				if (UNiagaraSpriteRendererProperties* Sprites = Cast<UNiagaraSpriteRendererProperties>(Renderer))
				{
					Sprites->Material = Kind.Material;
					Sprites->FacingMode = Kind.bFlat ? ENiagaraSpriteFacingMode::CustomFacingVector : ENiagaraSpriteFacingMode::FaceCamera;
					Sprites->Alignment = Kind.bFlat ? ENiagaraSpriteAlignment::CustomAlignment : Kind.bStretched ? ENiagaraSpriteAlignment::VelocityAligned : ENiagaraSpriteAlignment::Unaligned;
					Sprites->PostEditChange();
					return true;
				}
			}
		}
		return false;
	}
}

FString ULimanParticleLibrary::MakeParticles(const FString& Path, const TArray<FLimanParticles>& Kinds)
{
	using namespace LimanParticles;
	TArray<FText> Wrong;
	FNiagaraExternalEditContext Making;
	UNiagaraSystem* System = FUtilities::CreateNiagaraSystem(FPackageName::GetShortName(Path), FPackageName::GetLongPackagePath(Path), nullptr, Making);
	if (!System)
	{
		Wrong = Making.Errors;
	}
	else
	{
		float Longest = 0.f;
		bool bEnds = true;
		for (const FLimanParticles& Kind : Kinds)
		{
			AddKind(System, Kind, Wrong);
			Longest = FMath::Max(Longest, Kind.Seconds);
			bEnds &= Kind.Seconds > 0.f;
		}
		if (bEnds) // Then the whole ends too, and cleans itself up.
		{
			FNiagaraExternalEditContext Context(System);
			const FNiagaraExt_StackItemReference State(System, NAME_None, "SystemUpdateScript", "SystemState");
			SetChoice(State, Loops, "Loop Behavior", TEXT("Once"), Context);
			SetCode(State, "Loop Duration", FString::SanitizeFloat(Longest), Context);
			Wrong.Append(Context.Errors);
		}
	}
	if (Wrong.IsEmpty())
	{
		for (const FLimanParticles& Kind : Kinds)
		{
			if (!Dress(*System, Kind)) { Wrong.Add(FText::FromString(Kind.Name.ToString() + TEXT(" is not drawn as sprites"))); }
		}
		System->RequestCompile(true);
		System->WaitForCompilationComplete(true, false);
		FNiagaraExternalEditContext Context(System);
		FNiagaraExt_SystemCompileState State;
		FUtilities::GetSystemCompileState(System, State, Context);
		for (const FNiagaraExt_ScriptCompileInfo& Script : State.Scripts)
		{
			if (!Script.ErrorSummary.IsEmpty() || Script.LastCompileStatus == ENiagaraExt_ScriptCompileStatus::Error)
			{
				Wrong.Add(FText::FromString(FString::Printf(TEXT("%s %s: %s"), *Script.EmitterName.ToString(), *Script.ScriptName.ToString(), *Script.ErrorSummary)));
			}
		}
	}
	return FString::JoinBy(Wrong, TEXT("\n"), [](const FText& Text) { return Text.ToString(); });
}
