#pragma once

#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
THIRD_PARTY_INCLUDES_START
#include "avian.hpp"
THIRD_PARTY_INCLUDES_END

struct FFalconInput
{
    float Throttle = 0;
    float Steer = 0;
    float Climb = 0;
    bool Stroke = false;

    static FFalconInput Boundary(float Seconds)
    {
        FFalconInput I;
        I.Steer = Seconds>.63f && Seconds<3.74f ? 1.f : 0.f;
        I.Stroke = Seconds>2.17f && Seconds<2.85f;
        return I;
    }

    // Reproducible pilot inputs for listening tests. No sound triggers here.
    static FFalconInput Demo(float Route)
    {
        FFalconInput I;
        if (Route < 1.6f) I.Throttle = -1;
        if (Route > 2 && Route < 5) I.Throttle = 1;
        if (Route > 10 && Route < 12) I.Throttle = -1;
        if (Route > 15 && Route < 18) I.Throttle = 1;
        if (Route > 19.8f && Route < 21.5f) I.Steer = .63f;
        if (Route > 22 && Route < 25) I.Climb = .71f;
        if (Route > 26 && Route < 28) I.Steer = -.68f;
        I.Stroke = (Route > 1 && Route < 2.5f) || (Route > 12 && Route < 13.1f) || (Route > 23 && Route < 24);
        return I;
    }
};

// Straighten the route into (arc length, right, up) metres. The continuous
// swept box has no gaps at bends or spurious caps between adjacent segments.
struct FFalconCorridor
{
    static constexpr int SamplesPerSecond = 30;
    static constexpr int Last = 37*SamplesPerSecond;
    double Metres[Last+1]{};
    const FVector HalfBird{.33,.51,.20};
    FBox Bounds, Centres;

    FFalconCorridor()
    {
        using namespace peregrine;
        V Previous = position(0);
        for (int I=1; I<=Last; ++I)
        {
            const V P = position(float(I)/SamplesPerSecond);
            Metres[I] = Metres[I-1]+len(P-Previous);
            Previous = P;
        }
        Bounds = FBox(FVector(-HalfBird.X,-3.36,-.64),FVector(Metres[Last]+HalfBird.X,3.36,7.7));
        Centres = FBox(Bounds.Min+HalfBird,Bounds.Max-HalfBird);
    }

    static const FFalconCorridor& Get()
    {
        static const FFalconCorridor Path;
        return Path;
    }

    double Distance(double T) const
    {
        const double F = T*SamplesPerSecond;
        const int I = FMath::Clamp(FMath::FloorToInt(F),0,Last-1);
        return FMath::Lerp(Metres[I],Metres[I+1],F-I);
    }

    static void Basis(float T, peregrine::V& F, peregrine::V& R, peregrine::V& U)
    {
        using namespace peregrine;
        F = norm(position(T+.025f)-position(T-.025f));
        R = norm(v(F.z,0,-F.x));
        U = cross(F,R);
    }

    // First exiting face of the swept bird box. Signed axes are 1=ends,
    // 2=side walls, 3=floor/ceiling. Contact is inclusive even on a long frame.
    int Sweep(FVector From, FVector To, double& Fraction) const
    {
        int Face = 0;
        Fraction = 1;
        for (int Axis=0; Axis<3; ++Axis)
        {
            const double D = To[Axis]-From[Axis];
            if (D==0) continue;
            const double Edge = D>0 ? Centres.Max[Axis] : Centres.Min[Axis];
            const double At = (Edge-From[Axis])/D;
            if (At>=0 && At<=Fraction)
            {
                Fraction = At;
                Face = (D>0 ? 1 : -1)*(Axis+1);
            }
        }
        return Face;
    }
};

struct FFalconPilot
{
    float Rate = 1, Side = 0, Height = 0, Roll = 0, Pitch = 0;
    float StrokePhase = 0, StrokeMix = 0, FlockOffset = 0;
    bool Stroking = false;
    int Direction = 1, Hits = 0, Face = 0;
    float Turn = 0, HitSide = 0, HitHeight = 0, TurnSign = 1;
    bool LatchSteer = false, LatchClimb = false;
    double FlowOffset = 0;
    static constexpr float TurnSeconds = 1.45f;

    float Progress() const { return peregrine::smooth5(0,TurnSeconds,Turn); }
    float FlowTime(float T) const { return T+float(FlowOffset); }

    void Advance(double& Route, float Elapsed, FFalconInput Input, bool Once=false)
    {
        // Bound integration error on hitches. Do not drop distance or skip faces.
        const int Steps = FMath::Max(1,FMath::CeilToInt(Elapsed*90.f));
        for (int I=0; I<Steps; ++I)
        {
            const float Dt = Elapsed/Steps;
            const double Before = Route;
            Step(Route,Dt,Input,Once);
            const double Moved = Route-Before;
            FlowOffset += Dt-Moved;
            // World motion does not reverse on a U-turn. Keep the original
            // telephoto framing while tracking the flock on a forward approach.
            if (Direction>0 && !Face && Route<19.45) FlockOffset=0;
            else FlockOffset += float(Dt-Moved);
            if (Once && Route>=peregrine::durationSeconds) break;
        }
    }

    void Step(double& Route, float Dt, FFalconInput Input, bool Once)
    {
        using namespace peregrine;
        auto Ease = [Dt](float& X, float Target, float Tau) { X += (Target-X)*(1-expf(-Dt/Tau)); };
        if (!Input.Steer) LatchSteer=false;
        if (!Input.Climb) LatchClimb=false;
        if (Face || LatchSteer) Input.Steer=0;
        if (Face || LatchClimb) Input.Climb=0;
        Ease(Roll, Input.Steer, .22f);
        Ease(Pitch, Input.Climb, .27f);
        if (Input.Stroke) Stroking = true;
        if (Stroking)
        {
            StrokePhase += Dt * 2.28f;
            if (StrokePhase >= 1)
            {
                StrokePhase = fract(StrokePhase);
                Stroking = Input.Stroke;
                if (!Stroking) StrokePhase = 0;
            }
        }
        Ease(StrokeMix, Stroking ? 1.f : 0.f, Stroking ? .068f : .125f);

        if (Face)
        {
            Turn += Dt;
            Side = HitSide*(1-Progress());
            Height = HitHeight*(1-Progress());
            if (Turn>=TurnSeconds)
            {
                Direction = -Direction;
                Turn = 0;
                Face = 0;
                Rate = .14f;
                Roll = Pitch = 0;
            }
            return;
        }
        const auto& Box = FFalconCorridor::Get();
        Ease(Rate, 1+.51f*Input.Throttle, .36f);
        const double End = Route+double(Dt)*Rate*Direction;
        const FVector From(Box.Distance(Route),Side,Height);
        Ease(Side, Direction*Roll*3.75f, .43f);
        Ease(Height, Pitch>0 ? Pitch*9.f : Pitch*.61f, .48f);
        const FVector To(Box.Distance(End),Side,Height);
        double Fraction;
        Face = Box.Sweep(From,To,Fraction);
        if (!Face || (Face==1 && Once))
        {
            Face=0;
            Route=End;
            return;
        }
        const FVector Contact = Box.Centres.GetClosestPointTo(FMath::Lerp(From,To,Fraction));
        Route = FMath::Clamp(FMath::Lerp(Route,End,Fraction),0.,double(durationSeconds));
        if (Face==1) Route=durationSeconds;
        if (Face==-1) Route=0;
        HitSide = Side = float(Contact.Y);
        HitHeight = Height = float(Contact.Z);
        TurnSign = FMath::Abs(Face)==2 ? (Face>0 ? -1.f : 1.f)*Direction : (Side>0 ? -1.f : 1.f)*Direction;
        LatchSteer = Input.Steer!=0;
        LatchClimb = Input.Climb!=0;
        Rate = 0;
        ++Hits;
    }

    peregrine::Sight View(float T) const
    {
        using namespace peregrine;
        auto S = gaze(T);
        V Forward,Right,Up;
        FFalconCorridor::Basis(T,Forward,Right,Up);
        S.p += Side*Right + Height*Up;
        const float Q = Progress();
        const float Return = Direction>0 ? Q : 1-Q;
        // Blend out the cinematic zoom before yawing. Reversing the centreline
        // tangent, rather than the original gaze, keeps the return flight level.
        const float Align = smooth(0,.32f,Return);
        if (Align>0)
        {
            const V F = norm(lerp(S.f,Forward,Align));
            const V R = norm(cross(lerp(S.u,Up,Align),F));
            S.u = cross(F,R);
            const float A = (Direction<0 ? PiF : 0.f)+TurnSign*PiF*Q;
            S.f = F*cosf(A)+R*sinf(A);
            S.r = R*cosf(A)-F*sinf(A);
            S.lens = lerp(S.lens,1.01f,Align);
            S.bank *= 1-Align;
        }
        const float Angle = Roll*.31f+TurnSign*.43f*sinf(PiF*Q);
        S.bank += Angle;
        const V R = S.r*cosf(Angle)-S.u*sinf(Angle);
        const V U = S.u*cosf(Angle)+S.r*sinf(Angle);
        S.r = R;
        const float Rise = Pitch*.102f;
        S.u = U*cosf(Rise)-S.f*sinf(Rise);
        S.f = S.f*cosf(Rise)+U*sinf(Rise);
        return S;
    }

    peregrine::avian::Wing Wing(float T, float Sign) const
    {
        using namespace peregrine;
        avian::Wing W(T,Sign);
        const float Q = Progress();
        const float Return = Direction>0 ? Q : 1-Q;
        W.time = FlowTime(T);
        W.tuck *= (1-Return)*(1-StrokeMix);
        W.expose = lerp(W.expose,.34f+.14f*Sign*Roll+.09f*sinf(W.time*3+Sign),Return);
        W.expose += .39f*sinf(PiF*Q);
        W.expose = lerp(W.expose, .77f+.09f*Roll*Sign, StrokeMix);
        W.beat = lerp(W.beat*(1-Return), sinf(2*PiF*StrokePhase), StrokeMix);
        return W;
    }

    peregrine::Mesh Wings(float T) const
    {
        using namespace peregrine;
        Mesh M;
        if (Direction>0 && !Face && StrokeMix<.002f && ((T>6.8f&&T<8.87f)||(T>10.75f&&T<18.76f))) return M;
        for (float Sign : {-1.f, 1.f})
        {
            const auto W = Wing(T, Sign);
            if (W.expose > .025f || W.beat > .04f) avian::feathers(M,W);
        }
        return M;
    }
};
