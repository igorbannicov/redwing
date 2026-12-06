#pragma once

#include "Model.h"

// Drag-and-drop modulation: a mod source dropped on a knob takes a free slot of the matrix (source -> the knob's
// target). Shared by the editor and the self-test.
namespace ModMatrix
{
    // ModDest of a knob's parameter, dstOff when it is no matrix target
    inline int destFor (int paramIndex)
    {
        switch (paramIndex)
        {
            case Pid::osc1Level:  return dstOsc1Level;
            case Pid::osc2Level:  return dstOsc2Level;
            case Pid::osc1Pos:    return dstOsc1Pos;
            case Pid::osc2Pos:    return dstOsc2Pos;
            case Pid::osc1Detune:
            case Pid::osc2Detune: return dstDetune;
            case Pid::fmAmount:   return dstFm;
            case Pid::subLevel:   return dstSub;
            case Pid::noiseLevel: return dstNoise;
            case Pid::cutoff:     return dstCutoff1;
            case Pid::reso:       return dstReso1;
            case Pid::cutoff2:    return dstCutoff2;
            case Pid::reso2:      return dstReso2;
            case Pid::drive:      return dstDrive;
            case Pid::master:     return dstAmp;
            case Pid::lfoRate:    return dstLfo1Rate;
            case Pid::lfo2Rate:   return dstLfo2Rate;
            default:              return dstOff;
        }
    }

    inline int choiceOf (const ParamAccess& p, int index) { return cx::roundInt (p.get (index)); }

    // Slot taken by source -> dest (1-based): the one already there, else the first free one (source or target Off),
    // which gets amount 0.3; 0 = all used
    inline int assign (ParamAccess& p, int source, int dest)
    {
        for (int i = 0; i < numModSlots; ++i)
            if (choiceOf (p, Pid::modSrc (i)) == source && choiceOf (p, Pid::modDst (i)) == dest)
                return i + 1;
        for (int i = 0; i < numModSlots; ++i)
            if (choiceOf (p, Pid::modSrc (i)) == srcOff || choiceOf (p, Pid::modDst (i)) == dstOff)
            {
                p.set (Pid::modSrc (i), (float) source);
                p.set (Pid::modDst (i), (float) dest);
                p.set (Pid::modAmt (i), 0.3f);
                return i + 1;
            }
        return 0;
    }

    inline void clear (ParamAccess& p, int slot)   // slot 0-based
    {
        p.set (Pid::modSrc (slot), (float) srcOff);
        p.set (Pid::modDst (slot), (float) dstOff);
        p.set (Pid::modAmt (slot), 0.0f);
    }
}
