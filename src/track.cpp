#include "track_impl.h"

namespace symusic {

extern template std::string Track<Tick>::to_string() const;
extern template std::string Track<Quarter>::to_string() const;
extern template std::string Track<Second>::to_string() const;
extern template std::string Track<Tick>::summary() const;
extern template std::string Track<Quarter>::summary() const;
extern template std::string Track<Second>::summary() const;

template struct Track<Tick>;
template struct Track<Quarter>;
template struct Track<Second>;

}   // namespace symusic
