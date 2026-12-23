#pragma once

#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
THIRD_PARTY_INCLUDES_START
#include "avian.hpp"
#include "land.hpp"
THIRD_PARTY_INCLUDES_END

struct FFalconInput
{
    float Throttle = 0, Steer = 0, Climb = 0;
    float YawDelta = 0, PitchDelta = 0;
    bool Stroke = false, Boost = false, Slow = false;

    static FFalconInput Boundary(float Seconds)
    {
        FFalconInput I;
        I.Throttle = Seconds>.25f && Seconds<5.45f ? 1.f : 0.f;
        I.Stroke = Seconds>2.17f && Seconds<2.85f;
        return I;
    }

    // Test only. Same local inputs as manual flight, no camera stepping or waypoints.
    static FFalconInput Explore(float Seconds, float Dt)
    {
        FFalconInput I;
        I.Throttle = Seconds>.4f && Seconds<10.2f;
        I.Steer = Seconds>1.25f && Seconds<3.75f ? 1 : 0;
        I.Climb = Seconds>2.f && Seconds<4.5f ? 1 : 0;
        I.Boost = Seconds>4.7f && Seconds<8.5f;
        I.Stroke = Seconds>2.6f && Seconds<3.7f;
        I.YawDelta = Dt*(Seconds>3.6f && Seconds<5.4f ? -.63f : Seconds>6.3f && Seconds<9.25f ? .79f : 0);
        I.PitchDelta = Dt*(Seconds>1.f && Seconds<2.4f ? .18f : Seconds>5.f && Seconds<7.f ? -.122f : 0);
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

// World metres in the source coordinate system: X east, Y up, Z north.
// The entire playable region shares this one axis-aligned box.
struct FFalconAirspace
{
    static constexpr float East = 1000, South = -960, North = 1600, Ceiling = 1600;
    static constexpr float Margin = .55f;
    static FBox Bounds() { return FBox(FVector(-East,0,South),FVector(East,Ceiling,North)); }

    // Only the four vertical faces cause a reversal. Resolve the earliest
    // contact along the whole displacement, including a corner or a hitch.
    static int Sweep(peregrine::V A, peregrine::V B, float& Fraction)
    {
        int Face=0;
        Fraction=1;
        auto Test=[&](float From,float To,float Lo,float Hi,int Axis)
        {
            if (To==From || (To>Lo && To<Hi)) return;
            const float At=((To>From?Hi:Lo)-From)/(To-From);
            if (At>=0 && At<=Fraction)
            {
                Fraction=At;
                Face=To>From?Axis:-Axis;
            }
        };
        Test(A.x,B.x,-East+Margin,East-Margin,1);
        Test(A.z,B.z,South+Margin,North-Margin,2);
        return Face;
    }
};

struct FFalconFreeFlight
{
    using V = peregrine::V;
    V P{}, Velocity{}, Contact{}, Retreat{};
    float Yaw=0, Pitch=0, Roll=0, Turn=0, HitYaw=0, TurnSign=1;
    int Face=0, Hits=0;
    static constexpr float TurnSeconds=1.18f;

    void Start(int Location=0)
    {
        using namespace peregrine;
        *this=FFalconFreeFlight{};
        switch (Location)
        {
        case 1: P=v(-191,843,-583); Yaw=.97f; Pitch=-.13f; break;
        case 2: P=v(channel(-112),6,-112); Pitch=-.025f; break;
        case 3: P=v(channel(365),32,365); Yaw=-.42f; Pitch=-.065f; break;
        case 4: P=v(36,267,1510); Pitch=-.1f; break; // North edge test
        default: P=v(channel(-145),96,-145); Pitch=-.19f; break;
        }
    }

    V Forward() const
    {
        return {sinf(Yaw)*cosf(Pitch),sinf(Pitch),cosf(Yaw)*cosf(Pitch)};
    }

    peregrine::Sight View() const
    {
        using namespace peregrine;
        const V F=Forward(), R=v(cosf(Yaw),0,-sinf(Yaw)), U=cross(F,R);
        return {P,R*cosf(Roll)-U*sinf(Roll),U*cosf(Roll)+R*sinf(Roll),F,1.04f,Roll,0};
    }

    void Step(const FFalconInput& I,float Dt,float Fraction,const peregrine::alpine::Land* Terrain)
    {
        using namespace peregrine;
        if (Face)
        {
            Turn+=Dt;
            const float U=smooth5(0,TurnSeconds,Turn);
            Yaw=HitYaw+TurnSign*PiF*U;
            Roll=TurnSign*.44f*sinf(PiF*U);
            P=Contact+Retreat*U;
            if (Turn>=TurnSeconds) { Face=0; Turn=Roll=0; }
            return;
        }

        const float PriorSpeed=dot(Velocity,Forward());
        Yaw=FMath::UnwindRadians(Yaw+I.YawDelta*Fraction);
        Pitch=clamp(Pitch+I.PitchDelta*Fraction,-1.54f,1.54f);
        const V Right=v(cosf(Yaw),0,-sinf(Yaw));
        V Command=Forward()*I.Throttle + Right*I.Steer + v(0,I.Climb,0);
        const float Speed=I.Slow ? 9.f : I.Boost ? 112.f : 46.f;
        Command*=Speed/max(1.f,len(Command));
        const float Response=len(Command)>.01f?.16f:.085f;
        // Smooth the speed, not the heading. Turning the camera while flying
        // forward must not leave the bird sliding along the old view vector.
        const float AlphaSpeed=1-expf(-Dt/Response);
        if (I.Throttle!=0 && I.Steer==0 && I.Climb==0)
            Velocity=Forward()*lerp(PriorSpeed,Speed*I.Throttle,AlphaSpeed);
        else
            Velocity=lerp(Velocity,Command,AlphaSpeed);
        if (len(Velocity)<.035f && len(Command)<.01f) Velocity={};
        const float Bank=clamp(.19f*I.Steer+.24f*I.YawDelta*Fraction/max(.0001f,Dt),-.51f,.51f);
        Roll=lerp(Roll,Bank,1-expf(-Dt/.14f));

        V Next=P+Velocity*Dt;
        float Alpha;
        const int Wall=FFalconAirspace::Sweep(P,Next,Alpha);
        Next=lerp(P,Next,Alpha);

        // Keep the player above the same eroded triangles as the valley mesh.
        // A steep slope blocks a horizontal push, never steers the camera.
        const auto Floor=[&](float X,float Z)
        {
            if (!Terrain) return .85f;
            const float H=Terrain->at(X,Z);
            return max(.85f,H+1.12f+smooth(605,715,H)*3.8f);
        };
        if (Next.y<Floor(Next.x,Next.z))
        {
            if (Floor(Next.x,Next.z)>max(P.y,Next.y)+.54f)
            {
                if (Floor(Next.x,P.z)>max(P.y,Next.y)+.54f) { Next.x=P.x; Velocity.x=0; }
                if (Floor(Next.x,Next.z)>max(P.y,Next.y)+.54f) { Next.z=P.z; Velocity.z=0; }
            }
            Next.y=max(Next.y,Floor(Next.x,Next.z));
            Velocity.y=max(0.f,Velocity.y);
        }
        if (Next.y>FFalconAirspace::Ceiling)
        {
            Next.y=FFalconAirspace::Ceiling;
            Velocity.y=min(0.f,Velocity.y);
        }
        P=Next;
        if (!Wall) return;
        const auto Bounds=FFalconAirspace::Bounds();
        const double Edge=Wall>0 ? Bounds.Max[FMath::Abs(Wall)==1?0:2] : Bounds.Min[FMath::Abs(Wall)==1?0:2];
        if (FMath::Abs((FMath::Abs(Wall)==1 ? P.x : P.z)-Edge)>FFalconAirspace::Margin+.003f) return;
        ++Hits;
        Face=Wall;
        HitYaw=Yaw;
        TurnSign=(Wall==1 || Wall==-2) ? -1.f : 1.f;
        Contact=P;
        const V Back=norm(v(-Velocity.x,0,-Velocity.z));
        const float Move=min(6.f,len(Velocity)*.18f);
        Retreat=Back*Move;
        // On shallow corner contacts, never retreat through an adjacent face.
        Retreat.x=clamp(P.x+Retreat.x,-FFalconAirspace::East+.8f,FFalconAirspace::East-.8f)-P.x;
        Retreat.z=clamp(P.z+Retreat.z,FFalconAirspace::South+.8f,FFalconAirspace::North-.8f)-P.z;
        float Raise=0;
        for(int J=1;J<=12;++J)
        {
            const float U=J/12.f;
            Raise=max(Raise,(Floor(P.x+U*Retreat.x,P.z+U*Retreat.z)-P.y)/U);
        }
        Retreat.y=min(Raise,FFalconAirspace::Ceiling-P.y);
        Velocity={};
        Roll=0;
    }
};

struct FFalconPilot
{
    bool Free = true;
    FFalconFreeFlight Flight;
    TSharedPtr<peregrine::alpine::Land> Terrain;
    float Rate=1, Side=0, Height=0, Roll=0, Pitch=0;
    float StrokePhase=0, StrokeMix=0, FlockOffset=0;
    bool Stroking=false;
    double FlowOffset=0;
    float FlowTime(float T) const { return Free ? T : T+float(FlowOffset); }

    void Reset(int Location=0)
    {
        const auto Land=Terrain;
        const bool WasFree=Free;
        *this=FFalconPilot{};
        Terrain=Land;
        Free=WasFree;
        Flight.Start(Location);
        if (Terrain) Flight.P.y=peregrine::max(Flight.P.y,Terrain->at(Flight.P.x,Flight.P.z)+2.f);
    }

    void Advance(double& Clock,float Elapsed,FFalconInput Input)
    {
        using namespace peregrine;
        const int Steps=FMath::Max(1,FMath::CeilToInt(Elapsed*(Free?180.f:90.f)));
        const float Dt=Elapsed/Steps;
        for (int I=0;I<Steps;++I)
        {
            if (Input.Stroke) Stroking=true;
            if (Stroking)
            {
                StrokePhase+=Dt*2.28f;
                if (StrokePhase>=1)
                {
                    StrokePhase=fract(StrokePhase);
                    Stroking=Input.Stroke;
                    if (!Stroking) StrokePhase=0;
                }
            }
            auto Ease=[Dt](float& X,float Goal,float Tau) { X+=(Goal-X)*(1-expf(-Dt/Tau)); };
            Ease(StrokeMix,Stroking?1.f:0.f,Stroking?.068f:.125f);
            if (Free)
            {
                Flight.Step(Input,Dt,1.f/Steps,Terrain.Get());
                Clock+=Dt;
                continue;
            }
            // Only the explicit PilotDemo drives the film's original path.
            Ease(Rate,1+.51f*Input.Throttle,.36f);
            Ease(Roll,Input.Steer,.22f);
            Ease(Pitch,Input.Climb,.27f);
            Ease(Side,Roll*3.75f,.43f);
            Ease(Height,Pitch>0 ? Pitch*9.f : Pitch*.61f,.48f);
            const double Moved=double(Dt)*Rate;
            Clock+=Moved;
            FlowOffset+=Dt-Moved;
            if (Clock<19.45) FlockOffset=0;
            else FlockOffset+=float(Dt-Moved);
        }
    }

    peregrine::Sight View(float T) const
    {
        if (Free) return Flight.View();
        using namespace peregrine;
        auto S=gaze(T);
        if (Side==0 && Height==0 && Roll==0 && Pitch==0) return S;
        const V F=norm(position(T+.025f)-position(T-.025f)), R=norm(v(F.z,0,-F.x));
        S.p+=Side*R+Height*cross(F,R);
        const float Angle=Roll*.31f, Rise=Pitch*.102f;
        S.bank+=Angle;
        const V U=S.u*cosf(Angle)+S.r*sinf(Angle);
        S.r=S.r*cosf(Angle)-S.u*sinf(Angle);
        S.u=U*cosf(Rise)-S.f*sinf(Rise);
        S.f=S.f*cosf(Rise)+U*sinf(Rise);
        return S;
    }

    bool BirdsVisible(float T) const { return Free || (T+FlockOffset>4.8f && T+FlockOffset<22.4f); }

    peregrine::Gull Gull(float T,int Id) const
    {
        using namespace peregrine;
        if (!Free) return bird(T+FlockOffset,Id);
        // A continuous river patrol, independent of player position or film duration.
        const float Phase=.090f*T-.42f+Id*.019f;
        auto Point=[&](float A) {
            const float Z=-22+201*sinf(A);
            return v(channel(Z)+7.1f*cosf(A)+5.2f*sinf(Id*4.7f+A*3),
                     6.8f+1.35f*sinf(4*A+Id)+.45f*Id+7*powf(sinf(A),8),Z);
        };
        const float Beat=sinf(T*20.3f+Id*4.7f)*(.52f+.44f*sinf(2.4f*T+Id));
        return {Point(Phase),norm(Point(Phase+.001f)-Point(Phase-.001f)),Beat,
                -.47f*powf(sinf(Phase),8),1.17f+.12f*cosf(8.f*Id)};
    }

    peregrine::Mesh Birds(float T) const
    {
        using namespace peregrine;
        if (!Free) return avian::flock(T+FlockOffset);
        Mesh M;
        for (int I=0;I<gullCount;++I)
        {
            const auto G=Gull(T,I);
            avian::gull(M,T,I,G,Gull(T-.038f,I).flap);
        }
        return M;
    }

    peregrine::avian::Wing Wing(float T,float Sign) const
    {
        using namespace peregrine;
        avian::Wing W(Free?0.f:T,Sign);
        W.time=FlowTime(T);
        if (Free)
        {
            const float Speed=len(Flight.Velocity);
            W.tuck=smooth(52,112,Speed)*(.59f+.4f*smooth(.1f,-.9f,Flight.Pitch));
            W.expose=.45f+.41f*Flight.Roll*Sign+.066f*sinf(T*2+Sign)+.19f*smooth(42,9,Speed);
            W.beat=0;
        }
        W.tuck*=1-StrokeMix;
        W.expose=lerp(W.expose,.77f+.09f*(Free?Flight.Roll:Roll)*Sign,StrokeMix);
        W.beat=lerp(W.beat,sinf(2*PiF*StrokePhase),StrokeMix);
        return W;
    }

    peregrine::Mesh Wings(float T) const
    {
        using namespace peregrine;
        Mesh M;
        if (!Free && StrokeMix<.002f && ((T>6.8f&&T<8.87f)||(T>10.75f&&T<18.76f))) return M;
        for (float Sign : {-1.f,1.f})
        {
            const auto W=Wing(T,Sign);
            if (W.expose>.025f || W.beat>.04f) avian::feathers(M,W);
        }
        return M;
    }
};
