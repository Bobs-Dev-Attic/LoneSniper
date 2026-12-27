#include "Player/SniperHUD.h"

#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Player/SniperCharacter.h"
#include "Weapons/SniperRifleComponent.h"

void ASniperHUD::BeginPlay()
{
	Super::BeginPlay();
	if (UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>())
	{
		Subsystem->OnBulletImpact.AddDynamic(this, &ASniperHUD::HandleImpact);
	}
}

void ASniperHUD::HandleImpact(const FBulletImpact& Impact)
{
	if (Impact.Shooter.Get() == GetOwningPawn())
	{
		const AActor* Actor = Impact.HitActor.Get();
		LastImpact = Impact;
		LastTarget = Actor ? Actor->GetName() : FString(TEXT("nothing"));
		bHasImpact = true;
	}
}

void ASniperHUD::DrawHUD()
{
	Super::DrawHUD();
	const ASniperCharacter* Sniper = Cast<ASniperCharacter>(GetOwningPawn());
	if (!Sniper || !Canvas)
	{
		return;
	}
	if (Sniper->IsScoped())
	{
		DrawScope(*Sniper);
	}
	else
	{
		DrawRect(FLinearColor::White, Canvas->ClipX * 0.5f - 1.f, Canvas->ClipY * 0.5f - 1.f, 3.f, 3.f);
	}
	DrawDamage(*Sniper);
	DrawReadout(*Sniper);
}

void ASniperHUD::DrawScope(const ASniperCharacter& Sniper)
{
	const float CentreX = Canvas->ClipX * 0.5f;
	const float CentreY = Canvas->ClipY * 0.5f;
	const float Radius = Canvas->ClipY * 0.47f;

	// Black out everything outside the scope circle.
	const float Row = 2.f;
	for (float Y = 0.f; Y < Canvas->ClipY; Y += Row)
	{
		const float Offset = Y + Row * 0.5f - CentreY;
		const float Half = FMath::Sqrt(FMath::Max(0.f, Radius * Radius - Offset * Offset));
		DrawRect(FLinearColor::Black, 0.f, Y, CentreX - Half, Row);
		DrawRect(FLinearColor::Black, CentreX + Half, Y, Canvas->ClipX - CentreX - Half, Row);
	}

	// Measure the scale by projecting a point 10 mils off axis, so the reticle is
	// exact at any magnification, resolution or aspect ratio.
	const FTransform& View = Sniper.GetCamera()->GetComponentTransform();
	const FVector Ahead = View.GetLocation() + View.GetUnitAxis(EAxis::X) * 100000.0;
	const FVector Centre = Project(Ahead);
	const FVector Side = Project(Ahead + View.GetUnitAxis(EAxis::Y) * 1000.0);
	const float PixelsPerMil = static_cast<float>(FMath::Abs(Side.X - Centre.X) / 10.0);

	const FLinearColor Ink = FLinearColor::Black;
	DrawLine(CentreX - Radius, CentreY, CentreX + Radius, CentreY, Ink, 1.f);
	DrawLine(CentreX, CentreY - Radius, CentreX, CentreY + Radius, Ink, 1.f);
	if (PixelsPerMil < 4.f)
	{
		return; // zooming in, or marks too dense to read
	}
	for (int32 Mil = 1; Mil * PixelsPerMil < Radius; ++Mil)
	{
		const float At = Mil * PixelsPerMil;
		const float Mark = Mil % 5 == 0 ? 10.f : 5.f;
		for (const float Sign : {-1.f, 1.f})
		{
			DrawLine(CentreX + Sign * At, CentreY - Mark, CentreX + Sign * At, CentreY + Mark, Ink, 1.f);
			DrawLine(CentreX - Mark, CentreY + Sign * At, CentreX + Mark, CentreY + Sign * At, Ink, 1.f);
		}
	}
}

void ASniperHUD::DrawDamage(const ASniperCharacter& Sniper)
{
	const float CentreX = Canvas->ClipX * 0.5f;
	const float CentreY = Canvas->ClipY * 0.5f;
	if (Sniper.IsDead())
	{
		DrawRect(FLinearColor(0.25f, 0.f, 0.f, 0.6f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		DrawText(TEXT("You were killed. Restarting..."), FLinearColor::White, CentreX - 160.f, CentreY, nullptr, 2.f);
		return;
	}
	const float Strength = 1.f - Sniper.GetSecondsSinceHit() / 2.f;
	if (Strength <= 0.f)
	{
		return;
	}
	DrawRect(FLinearColor(0.6f, 0.f, 0.f, 0.25f * Strength), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	// A red mark around the centre shows where the shot came from; up is straight ahead.
	const FVector To = Sniper.GetLastAttackerLocation() - Sniper.GetActorLocation();
	const double Angle = FMath::DegreesToRadians(To.Rotation().Yaw - Sniper.GetControlRotation().Yaw);
	const float X = static_cast<float>(FMath::Sin(Angle));
	const float Y = static_cast<float>(-FMath::Cos(Angle));
	const float Inner = Canvas->ClipY * 0.2f;
	const float Outer = Canvas->ClipY * 0.25f;
	DrawLine(CentreX + X * Inner, CentreY + Y * Inner, CentreX + X * Outer, CentreY + Y * Outer,
		FLinearColor(1.f, 0.f, 0.f, Strength), 8.f);
}

void ASniperHUD::DrawReadout(const ASniperCharacter& Sniper)
{
	const USniperRifleComponent& Rifle = *Sniper.GetRifle();
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Rounds %d/%d%s"), Rifle.GetRounds(), Rifle.MagazineSize,
		Rifle.IsReloading() ? TEXT("  reloading") : TEXT("")));
	Lines.Add(FString::Printf(TEXT("Zero %.0f m   Elev %+.1f mil   Wind %+.1f mil   %.1fx"), Rifle.GetZeroRange(),
		Rifle.GetElevationMils(), Rifle.GetWindageMils(), Sniper.GetMagnification()));
	Lines.Add(FString::Printf(TEXT("Health %.0f"), Sniper.GetHealth()));
	Lines.Add(FString::Printf(TEXT("Breath %.0f%%"), Sniper.GetBreath() * 100.f));

	if (const UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>())
	{
		const FVector Wind = Sniper.GetActorTransform().InverseTransformVectorNoScale(Subsystem->GetWind());
		Lines.Add(FString::Printf(TEXT("Air moving %.1f m/s %s, %.1f m/s %s"), FMath::Abs(Wind.Y),
			Wind.Y >= 0.0 ? TEXT("right") : TEXT("left"), FMath::Abs(Wind.X),
			Wind.X >= 0.0 ? TEXT("away") : TEXT("towards you")));
	}
	if (bHasImpact)
	{
		Lines.Add(FString::Printf(TEXT("Last hit: %s at %.0f m, %.0f m/s, %.0f J, %.2f s%s"), *LastTarget,
			LastImpact.RangeMetres, LastImpact.Speed, LastImpact.EnergyJoules, LastImpact.TimeOfFlight,
			LastImpact.bRicocheted ? TEXT(", ricochet") : LastImpact.bPenetrated ? TEXT(", went through") : TEXT("")));
	}

	float Y = Canvas->ClipY - 30.f - Lines.Num() * 22.f;
	for (const FString& Line : Lines)
	{
		DrawText(Line, FLinearColor::White, 30.f, Y, nullptr, 1.3f);
		Y += 22.f;
	}
}
