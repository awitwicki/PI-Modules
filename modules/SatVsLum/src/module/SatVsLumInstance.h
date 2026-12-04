#ifndef __SatVsLumInstance_h
#define __SatVsLumInstance_h

#include <pcl/Image.h>
#include <pcl/ProcessImplementation.h>

#include <satlum/Curve.h>

namespace pcl
{

class Thread;

class SatVsLumInstance : public ProcessImplementation
{
public:

   SatVsLumInstance( const MetaProcess* );
   SatVsLumInstance( const SatVsLumInstance& );

   void Assign( const ProcessImplementation& ) override;
   UndoFlags UndoMode( const View& ) const override;
   bool CanExecuteOn( const View&, String& whyNot ) const override;
   bool ExecuteOn( View& ) override;
   void* LockParameter( const MetaParameter*, size_type tableRow ) override;
   bool AllocateParameter( size_type sizeOrLength, const MetaParameter*, size_type tableRow ) override;
   size_type ParameterLength( const MetaParameter*, size_type tableRow ) const override;

   // Applies the curve to a real-time preview image in the calling thread.
   // Stops early, leaving the image half done, if 'owner' is aborted.
   void Preview( UInt16Image&, const Thread* owner = nullptr ) const;

private:

   // Indexed by SVLChannel: all colors, reds, greens, blues. The curves may
   // hold arbitrary rows when set from a script or an icon: every user works
   // on normalized copies.
   satlum::Curve p_curves[ 4 ];

   friend class SatVsLumInterface;
};

} // pcl

#endif   // __SatVsLumInstance_h
