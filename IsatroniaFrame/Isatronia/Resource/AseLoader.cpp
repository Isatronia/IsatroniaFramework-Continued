#include "AseLoader.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace Isatronia::Resource
{
	namespace
	{
		constexpr size_t cHeaderSize = 128;
		constexpr size_t cFrameHeaderSize = 16;
		constexpr unsigned __int16 cFileMagic = 0xA5E0;
		constexpr unsigned __int16 cFrameMagic = 0xF1FA;
		constexpr unsigned __int16 cLayerChunk = 0x2004;
		constexpr unsigned __int16 cCelChunk = 0x2005;
		constexpr unsigned __int16 cTagsChunk = 0x2018;
		constexpr unsigned __int16 cPaletteChunk = 0x2019;
		constexpr __int32 cDefaultFrameDurationMs = 100;

		inline bool isTransparentKey(const RGBAInfo& pixel, const AseLoadOptions& options)
		{
			if ( !options.hasTransparentKey )
			{
				return false;
			}
			return (options.transparentKey.r == pixel.r &&
				options.transparentKey.g == pixel.g &&
				options.transparentKey.b == pixel.b &&
				options.transparentKey.a == pixel.a);
		}

		template<typename T>
		T readValue(const std::vector<unsigned char>& data, size_t& pos, size_t end)
		{
			if (end < pos || end - pos < sizeof(T))
			{
				throw std::runtime_error("AseLoader: unexpected end of file.");
			}
			T value;
			memcpy(&value, data.data() + pos, sizeof(T));
			pos += sizeof(T);
			return value;
		}

		std::string readAseString(const std::vector<unsigned char>& data, size_t& pos, size_t end)
		{
			unsigned __int16 length = readValue<unsigned __int16>(data, pos, end);
			if (end - pos < static_cast<size_t>(length))
			{
				throw std::runtime_error("AseLoader: invalid string length (pos " + std::to_string(pos) + ", end " + std::to_string(end) + ", length " + std::to_string(length) + ").");
			}
			std::string result(reinterpret_cast<const char*>(data.data() + pos), length);
			pos += length;
			return result;
		}

		class CBitReader
		{
		public:
			CBitReader(const unsigned char* data, size_t size) :
				mData(data), mSize(size), mPos(0), mBitBuffer(0), mBitCount(0)
			{
				return;
			}

			unsigned int readBits(unsigned int count)
			{
				if (16 < count)
				{
					throw std::runtime_error("AseLoader: DEFLATE bit width is too large.");
				}
				while (mBitCount < count)
				{
					if (mSize <= mPos)
					{
						throw std::runtime_error("AseLoader: truncated DEFLATE stream.");
					}
					mBitBuffer |= static_cast<unsigned int>(mData[mPos]) << mBitCount;
					++mPos;
					mBitCount += 8;
				}
				unsigned int result = mBitBuffer & ((1u << count) - 1u);
				mBitBuffer >>= count;
				mBitCount -= count;
				return result;
			}

			void alignToByte()
			{
				if (0 != mBitCount)
				{
					mBitBuffer = 0;
					mBitCount = 0;
					++mPos;
				}
				return;
			}

			unsigned int readByte()
			{
				if (mSize <= mPos)
				{
					throw std::runtime_error("AseLoader: truncated DEFLATE stream.");
				}
				return mData[mPos++];
			}

			bool hasBytes(size_t count) const
			{
				return (mSize >= mPos && mSize - mPos >= count);
			}

		private:
			const unsigned char* mData;
			size_t mSize;
			size_t mPos;
			unsigned int mBitBuffer;
			unsigned int mBitCount;
		};

		class CHuffmanDecoder
		{
		public:
			void build(const std::vector<unsigned char>& codeLengths, size_t symbolCount)
			{
				mSymbols.clear();
				mMaxBits = 0;
				memset(mCounts, 0, sizeof(mCounts));
				for (unsigned __int32 length = 1; length <= 15; ++length)
				{
					for (size_t symbol = 0; symbol < symbolCount; ++symbol)
					{
						if (length == codeLengths[symbol])
						{
							if (symbol > 0xFFFF)
							{
								throw std::runtime_error("AseLoader: DEFLATE symbol is too large.");
							}
							mSymbols.push_back(static_cast<unsigned __int16>(symbol));
							++mCounts[length];
							mMaxBits = length;
						}
					}
				}
				return;
			}

			__int32 decode(CBitReader& reader) const
			{
				if (0 == mMaxBits)
				{
					throw std::runtime_error("AseLoader: invalid DEFLATE Huffman code.");
				}
				unsigned __int32 code = 0;
				unsigned __int32 first = 0;
				size_t index = 0;
				for (unsigned __int32 length = 1; length <= mMaxBits; ++length)
				{
					code = (code << 1) | reader.readBits(1);
					unsigned __int32 count = mCounts[length];
					if (code >= first && (code - first) < count)
					{
						return static_cast<__int32>(mSymbols[index + (code - first)]);
					}
					index += count;
					first = (first + count) << 1;
				}
				throw std::runtime_error("AseLoader: invalid DEFLATE Huffman code.");
			}

		private:
			std::vector<unsigned __int16> mSymbols;
			unsigned __int32 mCounts[16];
			unsigned __int32 mMaxBits;
		};

		CHuffmanDecoder buildFixedLiteralDecoder()
		{
			std::vector<unsigned char> lengths(288, 8);
			for (size_t symbol = 144; symbol <= 255; ++symbol)
			{
				lengths[symbol] = 9;
			}
			for (size_t symbol = 256; symbol <= 279; ++symbol)
			{
				lengths[symbol] = 7;
			}
			CHuffmanDecoder decoder;
			decoder.build(lengths, lengths.size());
			return decoder;
		}

		CHuffmanDecoder buildFixedDistanceDecoder()
		{
			std::vector<unsigned char> lengths(32, 5);
			CHuffmanDecoder decoder;
			decoder.build(lengths, lengths.size());
			return decoder;
		}

		void decodeDeflateBlock(CBitReader& reader, const CHuffmanDecoder& literalDecoder, const CHuffmanDecoder& distanceDecoder, std::vector<unsigned char>& output)
		{
			static const unsigned __int16 lengthBase[29] =
			{
				3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
				35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
			};
			static const unsigned char lengthExtra[29] =
			{
				0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
				3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
			};
			static const unsigned __int16 distanceBase[30] =
			{
				1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
				257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
			};
			static const unsigned char distanceExtra[30] =
			{
				0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
				7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
			};

			for (;;)
			{
				__int32 symbol = literalDecoder.decode(reader);
				if (symbol < 256)
				{
					output.push_back(static_cast<unsigned char>(symbol));
					continue;
				}
				if (256 == symbol)
				{
					break;
				}
				if (285 < symbol)
				{
					throw std::runtime_error("AseLoader: invalid DEFLATE length symbol.");
				}
				size_t lengthIndex = static_cast<size_t>(symbol - 257);
				unsigned int length = lengthBase[lengthIndex] + reader.readBits(lengthExtra[lengthIndex]);
				__int32 distanceSymbol = distanceDecoder.decode(reader);
				if (30 <= distanceSymbol)
				{
					throw std::runtime_error("AseLoader: invalid DEFLATE distance symbol.");
				}
				size_t distanceIndex = static_cast<size_t>(distanceSymbol);
				unsigned int distance = distanceBase[distanceIndex] + reader.readBits(distanceExtra[distanceIndex]);
				if (0 == distance || output.size() < distance)
				{
					throw std::runtime_error("AseLoader: invalid DEFLATE back reference.");
				}
				for (unsigned int copyIndex = 0; copyIndex < length; ++copyIndex)
				{
					output.push_back(output[output.size() - distance]);
				}
			}
			return;
		}

		unsigned long computeAdler32(const std::vector<unsigned char>& data)
		{
			unsigned long a = 1;
			unsigned long b = 0;
			for (size_t index = 0; index < data.size(); ++index)
			{
				a += data[index];
				if (65521 <= a)
				{
					a -= 65521;
				}
				b += a;
				if (65521 <= b)
				{
					b -= 65521;
				}
			}
			return (b << 16) | a;
		}

		std::vector<unsigned char> inflateZlib(const std::vector<unsigned char>& input, size_t expectedSize)
		{
			if (2 > input.size())
			{
				throw std::runtime_error("AseLoader: invalid zlib stream.");
			}
			unsigned int cmf = input[0];
			unsigned int flg = input[1];
			if (8 != (cmf & 0x0F) || 7 < (cmf >> 4) || 0 != ((cmf << 8 | flg) % 31))
			{
				throw std::runtime_error("AseLoader: invalid zlib header.");
			}
			size_t start = 2;
			if (0 != (flg & 0x20))
			{
				start += 4;
				if (input.size() < start)
				{
					throw std::runtime_error("AseLoader: invalid zlib dictionary header.");
				}
			}

			CBitReader reader(input.data() + start, input.size() - start);
			std::vector<unsigned char> output;
			output.reserve(expectedSize);

			for (;;)
			{
				unsigned int finalBlock = reader.readBits(1);
				unsigned int blockType = reader.readBits(2);
				if (0 == blockType)
				{
					reader.alignToByte();
					unsigned int length = reader.readByte();
					length |= reader.readByte() << 8;
					unsigned int negatedLength = reader.readByte();
					negatedLength |= reader.readByte() << 8;
					if (0xFFFF != (length ^ negatedLength))
					{
						throw std::runtime_error("AseLoader: invalid stored DEFLATE block.");
					}
					for (unsigned int index = 0; index < length; ++index)
					{
						output.push_back(static_cast<unsigned char>(reader.readByte()));
					}
				}
				else if (1 == blockType)
				{
					CHuffmanDecoder literalDecoder = buildFixedLiteralDecoder();
					CHuffmanDecoder distanceDecoder = buildFixedDistanceDecoder();
					decodeDeflateBlock(reader, literalDecoder, distanceDecoder, output);
				}
				else if (2 == blockType)
				{
					static const unsigned char codeLengthOrder[19] =
					{
						16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
					};
					unsigned int hlit = reader.readBits(5) + 257;
					unsigned int hdist = reader.readBits(5) + 1;
					unsigned int hclen = reader.readBits(4) + 4;
					std::vector<unsigned char> codeLengthCodeLengths(19, 0);
					for (unsigned int index = 0; index < hclen; ++index)
					{
						codeLengthCodeLengths[codeLengthOrder[index]] =
							static_cast<unsigned char>(reader.readBits(3));
					}
					CHuffmanDecoder codeLengthDecoder;
					codeLengthDecoder.build(codeLengthCodeLengths, codeLengthCodeLengths.size());

					size_t totalCodeLengths = static_cast<size_t>(hlit) + hdist;
					std::vector<unsigned char> codeLengths(totalCodeLengths, 0);
					size_t codeLengthIndex = 0;
					while (codeLengthIndex < totalCodeLengths)
					{
						__int32 symbol = codeLengthDecoder.decode(reader);
						if (0 <= symbol && symbol <= 15)
						{
							codeLengths[codeLengthIndex++] = static_cast<unsigned char>(symbol);
						}
						else if (16 == symbol)
						{
							if (0 == codeLengthIndex)
							{
								throw std::runtime_error("AseLoader: invalid DEFLATE repeat code.");
							}
							unsigned char previous = codeLengths[codeLengthIndex - 1];
							unsigned int repeat = 3 + reader.readBits(2);
							if (totalCodeLengths < codeLengthIndex + repeat)
							{
								throw std::runtime_error("AseLoader: invalid DEFLATE code length repeat.");
							}
							for (unsigned int index = 0; index < repeat; ++index)
							{
								codeLengths[codeLengthIndex++] = previous;
							}
						}
						else if (17 == symbol)
						{
							unsigned int repeat = 3 + reader.readBits(3);
							if (totalCodeLengths < codeLengthIndex + repeat)
							{
								throw std::runtime_error("AseLoader: invalid DEFLATE code length repeat.");
							}
							codeLengthIndex += repeat;
						}
						else if (18 == symbol)
						{
							unsigned int repeat = 11 + reader.readBits(7);
							if (totalCodeLengths < codeLengthIndex + repeat)
							{
								throw std::runtime_error("AseLoader: invalid DEFLATE code length repeat.");
							}
							codeLengthIndex += repeat;
						}
						else
						{
							throw std::runtime_error("AseLoader: invalid DEFLATE code length symbol.");
						}
					}

					std::vector<unsigned char> literalLengths(codeLengths.begin(), codeLengths.begin() + hlit);
					std::vector<unsigned char> distanceLengths(codeLengths.begin() + hlit, codeLengths.end());
					CHuffmanDecoder literalDecoder;
					literalDecoder.build(literalLengths, literalLengths.size());
					CHuffmanDecoder distanceDecoder;
					distanceDecoder.build(distanceLengths, distanceLengths.size());
					decodeDeflateBlock(reader, literalDecoder, distanceDecoder, output);
				}
				else
				{
					throw std::runtime_error("AseLoader: invalid DEFLATE block type.");
				}

				if (0 != finalBlock)
				{
					break;
				}
			}

			if (0 != expectedSize && output.size() != expectedSize)
			{
				throw std::runtime_error("AseLoader: DEFLATE output size mismatch.");
			}

			reader.alignToByte();
			if (reader.hasBytes(4))
			{
				unsigned long expectedAdler = reader.readByte() << 24;
				expectedAdler |= reader.readByte() << 16;
				expectedAdler |= reader.readByte() << 8;
				expectedAdler |= reader.readByte();
				if (expectedAdler != computeAdler32(output))
				{
					throw std::runtime_error("AseLoader: DEFLATE Adler-32 mismatch.");
				}
			}
			return output;
		}

		struct AseLayerInfo
		{
		public:
			__int32 mIndex;
			__int32 mType;
			__int32 mBlendMode;
			unsigned char mOpacity;
			bool mVisible;
		};

		struct AseCelData
		{
		public:
			__int32 mLayerIndex;
			__int32 mX;
			__int32 mY;
			unsigned char mOpacity;
			__int32 mZ;
			__int32 mLinkedFrame;
			__int32 mWidth;
			__int32 mHeight;
			bool mIsLinked;
			bool mCompressed;
			std::vector<unsigned char> mData;
			std::vector<RGBAInfo> mPixels;
		};

		void parseLayerChunk(const std::vector<unsigned char>& data, size_t chunkPos, size_t chunkSize, std::vector<AseLayerInfo>& layers)
		{
			size_t pos = chunkPos + 6;
			size_t end = chunkPos + chunkSize;
			unsigned __int16 flags = readValue<unsigned __int16>(data, pos, end);
			unsigned __int16 type = readValue<unsigned __int16>(data, pos, end);
			readValue<unsigned __int16>(data, pos, end);
			readValue<unsigned __int16>(data, pos, end);
			readValue<unsigned __int16>(data, pos, end);
			unsigned __int16 blendMode = readValue<unsigned __int16>(data, pos, end);
			unsigned char opacity = readValue<unsigned char>(data, pos, end);
			pos += 3;
			readAseString(data, pos, end);

			AseLayerInfo layer;
			layer.mIndex = static_cast<__int32>(layers.size());
			layer.mType = type;
			layer.mBlendMode = blendMode;
			layer.mOpacity = opacity;
			layer.mVisible = (0 != (flags & 0x0001));
			layers.push_back(layer);
			return;
		}

		void parseCelChunk(const std::vector<unsigned char>& data, size_t chunkPos, size_t chunkSize, std::vector<AseCelData>& frameCels)
		{
			size_t pos = chunkPos + 6;
			size_t end = chunkPos + chunkSize;
			unsigned __int16 layerIndex = readValue<unsigned __int16>(data, pos, end);
			__int16 x = readValue<__int16>(data, pos, end);
			__int16 y = readValue<__int16>(data, pos, end);
			unsigned char opacity = readValue<unsigned char>(data, pos, end);
			unsigned char celType = readValue<unsigned char>(data, pos, end);
			unsigned char z = readValue<unsigned char>(data, pos, end);
			pos += 7;

			AseCelData cel;
			cel.mLayerIndex = layerIndex;
			cel.mX = x;
			cel.mY = y;
			cel.mOpacity = opacity;
			cel.mZ = z;
			cel.mIsLinked = false;
			cel.mCompressed = false;
			cel.mLinkedFrame = -1;
			cel.mWidth = 0;
			cel.mHeight = 0;

			if (0 == celType)
			{
				cel.mWidth = readValue<unsigned __int16>(data, pos, end);
				cel.mHeight = readValue<unsigned __int16>(data, pos, end);
				if (end < pos)
				{
					throw std::runtime_error("AseLoader: invalid raw cel.");
				}
				cel.mData.assign(data.begin() + pos, data.begin() + end);
				pos = end;
			}
			else if (2 == celType)
			{
				cel.mCompressed = true;
				cel.mWidth = readValue<unsigned __int16>(data, pos, end);
				cel.mHeight = readValue<unsigned __int16>(data, pos, end);
				if (end < pos)
				{
					throw std::runtime_error("AseLoader: invalid compressed cel.");
				}
				cel.mData.assign(data.begin() + pos, data.begin() + end);
				pos = end;
			}
			else if (1 == celType)
			{
				cel.mIsLinked = true;
				cel.mLinkedFrame = readValue<__int16>(data, pos, end);
			}
			else if (3 == celType)
			{
				throw std::runtime_error("AseLoader: tilemap cels are not supported.");
			}
			else
			{
				throw std::runtime_error("AseLoader: unknown cel type.");
			}

			frameCels.push_back(cel);
			return;
		}

		void parseTagsChunk(const std::vector<unsigned char>& data, size_t chunkPos, size_t chunkSize, AseDocument& document)
		{
			size_t pos = chunkPos + 6;
			size_t end = chunkPos + chunkSize;
			unsigned __int16 tagCount = readValue<unsigned __int16>(data, pos, end);
			pos += 8;
			for (unsigned __int16 tagIndex = 0; tagIndex < tagCount; ++tagIndex)
			{
				AseTag tag;
				tag.fromFrame = readValue<__int16>(data, pos, end);
				tag.toFrame = readValue<__int16>(data, pos, end);
				tag.loopDirection = readValue<unsigned char>(data, pos, end);
				readValue<unsigned char>(data, pos, end);
				pos += 6;
				pos += 4;
				readValue<unsigned char>(data, pos, end);
				tag.name = readAseString(data, pos, end);
				if (tag.name.empty())
				{
					tag.name = "tag" + std::to_string(static_cast<__int32>(tagIndex) + 1);
				}
				document.tags.push_back(tag);
			}
			return;
		}

		void parsePaletteChunk(const std::vector<unsigned char>& data, size_t chunkPos, size_t chunkSize, std::vector<RGBAInfo>& palette)
		{
			size_t pos = chunkPos + 6;
			size_t end = chunkPos + chunkSize;
			unsigned __int32 count = readValue<unsigned __int32>(data, pos, end);
			readValue<unsigned __int32>(data, pos, end);
			unsigned __int32 lastColorIndex = readValue<unsigned __int32>(data, pos, end);
			pos += 8;
			if (256 < count || 255 < lastColorIndex)
			{
				throw std::runtime_error("AseLoader: palette index is out of range.");
			}
			palette.resize(256, RGBAInfo(0, 0, 0, 0));
			for (unsigned __int32 index = 0; index < count; ++index)
			{
				readValue<unsigned __int16>(data, pos, end);
				unsigned char red = readValue<unsigned char>(data, pos, end);
				unsigned char green = readValue<unsigned char>(data, pos, end);
				unsigned char blue = readValue<unsigned char>(data, pos, end);
				unsigned char alpha = readValue<unsigned char>(data, pos, end);
				palette[static_cast<size_t>(index)] = RGBAInfo(red, green, blue, alpha);
			}
			return;
		}

		std::vector<RGBAInfo> decodePixelData(const std::vector<unsigned char>& data, const std::vector<RGBAInfo>& palette, __int16 colorDepth, __int32 width, __int32 height, const AseLoadOptions& options)
		{
			size_t pixelCount = static_cast<size_t>(width) * height;
			size_t bytesPerPixel = 0;
			if (32 == colorDepth)
			{
				bytesPerPixel = 4;
			}
			else if (8 == colorDepth)
			{
				bytesPerPixel = 1;
			}
			else
			{
				throw std::runtime_error("AseLoader: unsupported color depth.");
			}
			if (data.size() < pixelCount * bytesPerPixel)
			{
				throw std::runtime_error("AseLoader: cel pixel data is truncated.");
			}

			std::vector<RGBAInfo> pixels(pixelCount);
			for (size_t index = 0; index < pixelCount; ++index)
			{
				if (32 == colorDepth)
				{
					size_t offset = index * 4;
					unsigned char red = data[offset];
					unsigned char green = data[offset + 1];
					unsigned char blue = data[offset + 2];
					unsigned char alpha = data[offset + 3];
					RGBAInfo pixel(red, green, blue, alpha);
					pixels[index] = isTransparentKey(pixel, options) ? RGBAInfo(0, 0, 0, 0) : pixel;
				}
				else
				{
					unsigned char paletteIndex = data[index];
					if (palette.size() <= paletteIndex)
					{
						throw std::runtime_error("AseLoader: indexed pixel is outside the palette.");
					}
					RGBAInfo pixel = palette[paletteIndex];
					pixels[index] = isTransparentKey(pixel, options) ? RGBAInfo(0, 0, 0, 0) : pixel;
				}
			}
			return pixels;
		}

		void blendPixel(RGBAInfo& destination, const RGBAInfo& source)
		{
			if (0 == source.a)
			{
				return;
			}
			if (0 == destination.a)
			{
				destination = source;
				return;
			}

			float sourceAlpha = static_cast<float>(source.a) / 255.0f;
			float destinationAlpha = static_cast<float>(destination.a) / 255.0f;
			float outputAlpha = sourceAlpha + destinationAlpha * (1.0f - sourceAlpha);
			if (0.0f >= outputAlpha)
			{
				destination = RGBAInfo(0, 0, 0, 0);
				return;
			}

			float red = (static_cast<float>(source.r) * sourceAlpha
				+ static_cast<float>(destination.r) * destinationAlpha * (1.0f - sourceAlpha)) / outputAlpha;
			float green = (static_cast<float>(source.g) * sourceAlpha
				+ static_cast<float>(destination.g) * destinationAlpha * (1.0f - sourceAlpha)) / outputAlpha;
			float blue = (static_cast<float>(source.b) * sourceAlpha
				+ static_cast<float>(destination.b) * destinationAlpha * (1.0f - sourceAlpha)) / outputAlpha;
			destination = RGBAInfo(
				static_cast<UCHAR>(red + 0.5f),
				static_cast<UCHAR>(green + 0.5f),
				static_cast<UCHAR>(blue + 0.5f),
				static_cast<UCHAR>(outputAlpha * 255.0f + 0.5f));
			return;
		}

		void compositeCel(std::vector<RGBAInfo>& canvas, const AseCelData& cel, const AseLayerInfo& layer, const AseDocument& document)
		{
			if (!layer.mVisible)
			{
				return;
			}
			unsigned int opacityMultiplier = static_cast<unsigned int>(layer.mOpacity) * cel.mOpacity;
			for (__int32 y = 0; y < cel.mHeight; ++y)
			{
				__int32 destinationY = cel.mY + y;
				if (0 > destinationY || document.height <= destinationY)
				{
					continue;
				}
				for (__int32 x = 0; x < cel.mWidth; ++x)
				{
					__int32 destinationX = cel.mX + x;
					if (0 > destinationX || document.width <= destinationX)
					{
						continue;
					}
					RGBAInfo source = cel.mPixels[static_cast<size_t>(y) * cel.mWidth + x];
					if (0 == source.a)
					{
						continue;
					}
					unsigned int alpha = static_cast<unsigned int>(source.a) * opacityMultiplier / (255 * 255);
					if (0 == alpha)
					{
						continue;
					}
					RGBAInfo adjusted(source.r, source.g, source.b, static_cast<UCHAR>(alpha));
					size_t canvasIndex = static_cast<size_t>(destinationY) * document.width + destinationX;
					blendPixel(canvas[canvasIndex], adjusted);
				}
			}
			return;
		}

		bool celLess(const AseCelData& left, const AseCelData& right)
		{
			if (left.mLayerIndex != right.mLayerIndex)
			{
				return left.mLayerIndex < right.mLayerIndex;
			}
			return left.mZ < right.mZ;
		}
	}

	AseDocument AseLoader::load(const std::filesystem::path& path, const AseLoadOptions& options)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			throw std::runtime_error("AseLoader: file not found (path: " + path.string() + " )");
		}
		std::vector<unsigned char> data(
			(std::istreambuf_iterator<char>(file)),
			std::istreambuf_iterator<char>());
		if (cHeaderSize > data.size())
		{
			throw std::runtime_error("AseLoader: file is too small.");
		}

		size_t pos = 0;
		size_t end = data.size();
		unsigned __int32 fileSize = readValue<unsigned __int32>(data, pos, end);
		unsigned __int16 magic = readValue<unsigned __int16>(data, pos, end);
		unsigned __int16 frameCount = readValue<unsigned __int16>(data, pos, end);
		unsigned __int16 width = readValue<unsigned __int16>(data, pos, end);
		unsigned __int16 height = readValue<unsigned __int16>(data, pos, end);
		unsigned __int16 colorDepth = readValue<unsigned __int16>(data, pos, end);
		readValue<unsigned __int16>(data, pos, end);
		readValue<unsigned __int16>(data, pos, end);
		pos += 8;
		pos += 92;

		if (cFileMagic != magic)
		{
			throw std::runtime_error("AseLoader: invalid Aseprite magic number.");
		}
		if (fileSize != static_cast<unsigned __int32>(data.size()))
		{
			throw std::runtime_error("AseLoader: file size does not match the Aseprite header.");
		}
		if (0 == frameCount)
		{
			throw std::runtime_error("AseLoader: Aseprite file contains no frames.");
		}
		if (32 != colorDepth && 8 != colorDepth)
		{
			if (16 == colorDepth)
			{
				throw std::runtime_error("AseLoader: 16-bit grayscale cels are not supported.");
			}
			throw std::runtime_error("AseLoader: unsupported Aseprite color depth.");
		}

		AseDocument document;
		document.width = width;
		document.height = height;
		document.colorDepth = colorDepth;
		document.frames.reserve(frameCount);

		std::vector<AseLayerInfo> layers;
		std::vector<std::vector<AseCelData>> frameCels(frameCount);
		std::vector<RGBAInfo> palette(256, RGBAInfo(0, 0, 0, 0));
		bool hasPaletteChunk = false;

		size_t fileOffset = cHeaderSize;
		for (unsigned __int16 frameIndex = 0; frameIndex < frameCount; ++frameIndex)
		{
			size_t frameStart = fileOffset;
			if (end - fileOffset < cFrameHeaderSize)
			{
				throw std::runtime_error("AseLoader: frame header is truncated.");
			}
			unsigned __int32 frameSize = readValue<unsigned __int32>(data, fileOffset, end);
			unsigned __int16 frameMagic = readValue<unsigned __int16>(data, fileOffset, end);
			unsigned __int16 chunkCount = readValue<unsigned __int16>(data, fileOffset, end);
			unsigned __int16 durationMs = readValue<unsigned __int16>(data, fileOffset, end);
			fileOffset += 6;
			if (cFrameMagic != frameMagic)
			{
				throw std::runtime_error("AseLoader: invalid frame magic number.");
			}
			size_t frameEnd = frameStart + frameSize;
			if (data.size() < frameEnd)
			{
				throw std::runtime_error("AseLoader: frame size is out of range.");
			}

			AseFrame frame;
			frame.durationMs = durationMs;
			frame.pixels.assign(static_cast<size_t>(width) * height, RGBAInfo(0, 0, 0, 0));
			document.frames.push_back(std::move(frame));

			size_t chunkPos = fileOffset;
			for (unsigned __int16 chunkIndex = 0; chunkIndex < chunkCount; ++chunkIndex)
			{
				size_t chunkStart = chunkPos;
						if (frameEnd - chunkStart < 6)
				{
					throw std::runtime_error("AseLoader: chunk header is truncated.");
				}
				unsigned __int32 chunkSize = readValue<unsigned __int32>(data, chunkPos, end);
				unsigned __int16 chunkType = readValue<unsigned __int16>(data, chunkPos, end);
				if (6 > chunkSize || frameEnd - chunkStart < chunkSize)
				{
					throw std::runtime_error("AseLoader: chunk size is out of range.");
				}
				if (cLayerChunk == chunkType)
				{
					parseLayerChunk(data, chunkStart, chunkSize, layers);
				}
				else if (cCelChunk == chunkType)
				{
					parseCelChunk(data, chunkStart, chunkSize, frameCels[frameIndex]);
				}
				else if (cTagsChunk == chunkType)
				{
					parseTagsChunk(data, chunkStart, chunkSize, document);
				}
				else if (cPaletteChunk == chunkType)
				{
					parsePaletteChunk(data, chunkStart, chunkSize, palette);
					hasPaletteChunk = true;
				}
				chunkPos = chunkStart + chunkSize;
			}
			fileOffset = frameEnd;
		}

		if (8 == document.colorDepth && !hasPaletteChunk)
		{
			throw std::runtime_error("AseLoader: indexed Aseprite file is missing a palette.");
		}

		for (size_t tagIndex = 0; tagIndex < document.tags.size(); ++tagIndex)
		{
			AseTag& tag = document.tags[tagIndex];
			if (0 > tag.fromFrame || 0 > tag.toFrame ||
				tag.toFrame < tag.fromFrame ||
				static_cast<size_t>(tag.toFrame) >= document.frames.size())
			{
				throw std::runtime_error("AseLoader: tag frame range is invalid.");
			}
		}

		size_t pixelCount = static_cast<size_t>(document.width) * document.height;
		for (size_t frameIndex = 0; frameIndex < frameCels.size(); ++frameIndex)
		{
			std::vector<AseCelData>& cels = frameCels[frameIndex];
			for (size_t celIndex = 0; celIndex < cels.size(); ++celIndex)
			{
				AseCelData& cel = cels[celIndex];
				if (cel.mIsLinked)
				{
					if (0 > cel.mLinkedFrame || static_cast<size_t>(cel.mLinkedFrame) >= frameCels.size())
					{
						throw std::runtime_error("AseLoader: linked cel target frame is invalid.");
					}
					continue;
				}
				size_t expectedBytes = static_cast<size_t>(cel.mWidth) * cel.mHeight * (32 == document.colorDepth ? 4 : 1);
				std::vector<unsigned char> source;
				if (cel.mCompressed)
				{
					source = inflateZlib(cel.mData, expectedBytes);
				}
				else
				{
					source = cel.mData;
				}
				cel.mPixels = decodePixelData(source, palette, document.colorDepth, cel.mWidth, cel.mHeight, options);
			}
			std::sort(cels.begin(), cels.end(), celLess);
		}

		std::vector<bool> frameFinal(frameCels.size(), false);
		bool hasAnyLink = false;
		bool hasUnresolvedLink = false;
		for (size_t frameIndex = 0; frameIndex < frameCels.size(); ++frameIndex)
		{
			for (size_t celIndex = 0; celIndex < frameCels[frameIndex].size(); ++celIndex)
			{
				if (frameCels[frameIndex][celIndex].mIsLinked)
				{
					hasAnyLink = true;
					hasUnresolvedLink = true;
				}
			}
		}

		while (hasUnresolvedLink)
		{
			bool madeProgress = false;
			for (size_t frameIndex = 0; frameIndex < frameCels.size(); ++frameIndex)
			{
				if (frameFinal[frameIndex])
				{
					continue;
				}
				std::vector<RGBAInfo> canvas(pixelCount, RGBAInfo(0, 0, 0, 0));
				bool hasPendingLink = false;
				const std::vector<AseCelData>& cels = frameCels[frameIndex];
				for (size_t celIndex = 0; celIndex < cels.size(); ++celIndex)
				{
					const AseCelData& cel = cels[celIndex];
					size_t layerIndex = static_cast<size_t>(cel.mLayerIndex);
					if (layers.size() <= layerIndex)
					{
						throw std::runtime_error("AseLoader: cel references a missing layer.");
					}
					if (cel.mIsLinked)
					{
						size_t targetFrame = static_cast<size_t>(cel.mLinkedFrame);
						if (frameFinal[targetFrame])
						{
							AseCelData linkedCel = cel;
							linkedCel.mWidth = document.width;
							linkedCel.mHeight = document.height;
							linkedCel.mPixels = document.frames[targetFrame].pixels;
							compositeCel(canvas, linkedCel, layers[layerIndex], document);
						}
						else
						{
							hasPendingLink = true;
						}
					}
					else
					{
						compositeCel(canvas, cel, layers[layerIndex], document);
					}
				}
				if (!hasPendingLink)
				{
					document.frames[frameIndex].pixels.swap(canvas);
					frameFinal[frameIndex] = true;
					madeProgress = true;
				}
			}
			if (!madeProgress)
			{
				throw std::runtime_error("AseLoader: linked cel dependencies cannot be resolved.");
			}

			hasUnresolvedLink = false;
			for (size_t frameIndex = 0; frameIndex < frameCels.size(); ++frameIndex)
			{
				if (!frameFinal[frameIndex])
				{
					for (size_t celIndex = 0; celIndex < frameCels[frameIndex].size(); ++celIndex)
					{
						if (frameCels[frameIndex][celIndex].mIsLinked)
						{
							hasAnyLink = true;
					hasUnresolvedLink = true;
						}
					}
				}
			}
		}

		if (!hasAnyLink)
		{
			for (size_t frameIndex = 0; frameIndex < frameCels.size(); ++frameIndex)
			{
				if (frameFinal[frameIndex])
				{
					continue;
				}
				std::vector<RGBAInfo> canvas(pixelCount, RGBAInfo(0, 0, 0, 0));
				const std::vector<AseCelData>& cels = frameCels[frameIndex];
				for (size_t celIndex = 0; celIndex < cels.size(); ++celIndex)
				{
					const AseCelData& cel = cels[celIndex];
					size_t layerIndex = static_cast<size_t>(cel.mLayerIndex);
					if (layers.size() <= layerIndex)
					{
						throw std::runtime_error("AseLoader: cel references a missing layer.");
					}
					compositeCel(canvas, cel, layers[layerIndex], document);
				}
				document.frames[frameIndex].pixels.swap(canvas);
				frameFinal[frameIndex] = true;
			}
		}

		return document;
	}
}
