#pragma once

#include <pcl/Image.h>
#include <pcl/MetaParameter.h> // pcl_bool
#include <pcl/ProcessImplementation.h>

namespace pcl
{

class TemplateGainInstance : public ProcessImplementation
{
public:

   TemplateGainInstance( const MetaProcess* );
   TemplateGainInstance( const TemplateGainInstance& );

   void Assign( const ProcessImplementation& ) override;
   UndoFlags UndoMode( const View& ) const override;
   bool CanExecuteOn( const View&, String& whyNot ) const override;
   bool ExecuteOn( View& ) override;
   void* LockParameter( const MetaParameter*, size_type tableRow ) override;

   // Applies the process to a real-time preview image, in the calling thread.
   void Preview( UInt16Image& ) const;

private:

   float    p_amount;
   pcl_bool p_invert;

   friend class TemplateGainInterface;
};

} // pcl
